#include "Input/TouchInput.h"
#include "Config.h"
#include "Game.h"
#include "GameCommands/GameCommands.h"
#include "GameCommands/General/LoadSaveQuit.h"
#include "Graphics/Colour.h"
#include "Graphics/DrawingContext.h"
#include "Graphics/Gfx.h"
#include "Input.h"
#include "SceneManager.h"
#include "Ui.h"
#include "Ui/ScrollFlags.hpp"
#include "Ui/ToolManager.h"
#include "Ui/Widget.h"
#include "Ui/WindowManager.h"
#include "Viewport.hpp"
#include "World/StationManager.h"
#include "World/TownManager.h"

#include <SDL3/SDL_haptic.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>

using namespace OpenLoco::Ui;

namespace OpenLoco::Input::Touch
{
    // Tuning (milliseconds / density-independent pixels).
    static constexpr uint64_t kLongPressMs = 400;
    static constexpr uint64_t kLongPressIndicatorDelayMs = 120;
    static constexpr uint64_t kIndicatorFlashMs = 250;
    static constexpr uint64_t kTwoFingerTapMaxMs = 300;
    static constexpr float kTouchSlopDp = 10.0f;
    static constexpr float kPinchSnap = 1.41f;      // on release, snap to the next zoom level beyond this ratio
    static constexpr float kPinchOverscroll = 1.15f; // visual stretch allowed at the min/max zoom level
    static constexpr int32_t kTouchTargetExpand = 12; // logical px: taps this close to a button hit it
    static constexpr int32_t kCaptionTargetExpand = 8; // ...a bit less from a title bar (used for dragging)

    enum class Mode
    {
        none,
        pending,      // one finger down on map or list; waiting to see if it's a tap, drag or long-press
        uiPress,      // one finger acting as the left mouse button on a window widget
        pan,          // one finger panning the map
        toolDrag,     // one finger left-dragging with a tool active
        listScroll,   // one finger scrolling a list
        longPressed,  // right click sent; ignore the rest of this touch
        twoFinger,    // pinch / two-finger pan
        twoFingerEnd, // one of the two fingers lifted; wait for the other
    };

    enum class Target
    {
        map,
        list,
    };

    struct Finger
    {
        SDL_FingerID id = 0;
        float x = 0; // window pixels
        float y = 0;
    };

    static Mode _mode = Mode::none;
    static Target _target = Target::map;
    static Finger _f1;
    static Finger _f2;
    static float _startX = 0; // pixels, where finger 1 went down
    static float _startY = 0;
    static uint64_t _downTicks = 0;
    static float _panRemainderX = 0;
    static float _panRemainderY = 0;
    static float _listRemainder = 0;
    static float _lastCentroidX = 0;
    static float _lastCentroidY = 0;
    static float _zoomBaseDistance = 0;
    static float _pinchScale = 1.0f;
    static float _pinchPivotX = 0;
    static float _pinchPivotY = 0;
    static int32_t _uiOffsetX = 0; // logical offset applied to a widget press that was snapped to a nearby button
    static int32_t _uiOffsetY = 0;
    static bool _twoFingerMoved = false;
    static float _slopPx = 20.0f;

    static float _indicatorX = 0;
    static float _indicatorY = 0;
    static uint64_t _indicatorFlashStart = 0;

    static SDL_Haptic* _haptic = nullptr;
    static bool _hapticTried = false;
    static bool _textInputActive = false;
    static bool _touchActive = false;
    static uint64_t _keyboardLastVisible = 0;

    bool isEnabled()
    {
#ifdef __ANDROID__
        return true;
#else
        return false;
#endif
    }

    bool isTouchActive()
    {
        return isEnabled() && _touchActive;
    }

    void configureHints()
    {
        if (!isEnabled())
        {
            return;
        }
        // We translate touches ourselves; don't let SDL also emulate a mouse from them.
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
        SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
        // Keep the Android back button for the game instead of finishing the activity.
        SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    }

    static float scaleFactor()
    {
        return Config::get().scaleFactor;
    }

    static Ui::Point toLogical(float px, float py)
    {
        const auto scale = scaleFactor();
        return { static_cast<int32_t>(px / scale), static_cast<int32_t>(py / scale) };
    }

    static void toPixels(SDL_WindowID windowId, float nx, float ny, float& px, float& py)
    {
        int w = 0;
        int h = 0;
        if (auto* window = SDL_GetWindowFromID(windowId))
        {
            SDL_GetWindowSize(window, &w, &h);
            // Recompute the slop from the display density (cheap, and survives display changes).
            const float density = SDL_GetWindowDisplayScale(window);
            if (density > 0.0f)
            {
                _slopPx = kTouchSlopDp * density;
            }
        }
        const auto area = Ui::getRenderArea();
        px = nx * w - area.x;
        py = ny * h - area.y;
    }

    static void moveCursor(float px, float py)
    {
        const auto p = toLogical(px, py);
        Input::moveMouse(p.x, p.y, 0, 0);
    }

    static void mouseButton(float px, float py, uint32_t button)
    {
        // Buttons: 1 = left down, 2 = right down, 3 = left up, 4 = right up (see Input::processMessages).
        const auto p = toLogical(px, py);
        Input::moveMouse(p.x, p.y, 0, 0);
        Input::setPendingMouseInputUpdate();
        Input::enqueueMouseButton({ p, button });
        if (button == 2)
        {
            Input::setRightMouseButtonDown(true);
        }
        else if (button == 4)
        {
            Input::setRightMouseButtonDown(false);
        }
    }

    // Left button for a widget press, with the snap-to-button offset applied.
    static void uiButton(float px, float py, uint32_t button)
    {
        const auto p = toLogical(px, py);
        const Ui::Point target{ p.x + _uiOffsetX, p.y + _uiOffsetY };
        Input::moveMouse(target.x, target.y, 0, 0);
        Input::setPendingMouseInputUpdate();
        Input::enqueueMouseButton({ target, button });
    }

    static void hapticTick()
    {
        if (!_hapticTried)
        {
            _hapticTried = true;
            if (SDL_InitSubSystem(SDL_INIT_HAPTIC))
            {
                int count = 0;
                SDL_HapticID* ids = SDL_GetHaptics(&count);
                if (ids != nullptr && count > 0)
                {
                    _haptic = SDL_OpenHaptic(ids[0]);
                    if (_haptic != nullptr && !SDL_InitHapticRumble(_haptic))
                    {
                        SDL_CloseHaptic(_haptic);
                        _haptic = nullptr;
                    }
                }
                SDL_free(ids);
            }
        }
        if (_haptic != nullptr)
        {
            SDL_PlayHapticRumble(_haptic, 0.5f, 25);
        }
    }

    static void invalidateIndicator()
    {
        if (!Ui::isInitialized())
        {
            return;
        }
        const auto p = toLogical(_indicatorX, _indicatorY);
        constexpr int32_t r = 16;
        Gfx::invalidateRegion(p.x - r - 2, p.y - r - 2, p.x + r + 3, p.y + r + 3);
    }

    // Pans the main viewport so that the map follows the finger.
    static void panMainView(float dxPx, float dyPx)
    {
        if (SceneManager::isTitleMode())
        {
            return;
        }
        auto* main = WindowManager::getMainWindow();
        if (main == nullptr || main->viewports[0] == nullptr || main->hasFlags(WindowFlags::viewportNoScrolling))
        {
            return;
        }
        if (Windows::Main::viewportIsFocusedOnAnyEntity(*main))
        {
            Windows::Main::viewportUnfocusFromEntity(*main);
        }

        const auto scale = scaleFactor();
        _panRemainderX += dxPx / scale;
        _panRemainderY += dyPx / scale;
        const auto dx = static_cast<int32_t>(_panRemainderX);
        const auto dy = static_cast<int32_t>(_panRemainderY);
        _panRemainderX -= dx;
        _panRemainderY -= dy;
        if (dx == 0 && dy == 0)
        {
            return;
        }

        // Screen space -> world space (same arithmetic as right-mouse panning, without its 2x speed-up).
        const auto zoom = main->viewports[0]->zoom;
        const auto worldX = zoom.applyTo(std::abs(dx)) * (dx < 0 ? -1 : 1);
        const auto worldY = zoom.applyTo(std::abs(dy)) * (dy < 0 ? -1 : 1);
        main->viewportConfigurations[0].savedViewX -= worldX;
        main->viewportConfigurations[0].savedViewY -= worldY;
    }

    // Scrolls the list under the start of the touch, reusing the mouse-wheel code path.
    static void scrollList(float dyPx)
    {
        _listRemainder += dyPx / scaleFactor();
        const auto amount = static_cast<int32_t>(_listRemainder);
        if (amount == 0)
        {
            return;
        }
        _listRemainder -= amount;
        moveCursor(_startX, _startY);
        WindowManager::wheelInput(-amount);
    }

    static Ui::Window* mainWindowWithViewport()
    {
        if (SceneManager::isTitleMode())
        {
            return nullptr;
        }
        auto* main = WindowManager::getMainWindow();
        if (main == nullptr || main->viewports[0] == nullptr)
        {
            return nullptr;
        }
        return main;
    }

    static bool canZoom(int direction)
    {
        auto* main = mainWindowWithViewport();
        if (main == nullptr)
        {
            return false;
        }
        const auto level = static_cast<int8_t>(main->viewports[0]->zoom);
        return direction < 0 ? level > ZoomLevel::min : level < ZoomLevel::max;
    }

    // direction < 0: zoom in, > 0: zoom out; towards the given point (render-area pixels).
    static void zoomAt(float px, float py, int direction)
    {
        auto* main = mainWindowWithViewport();
        if (main == nullptr)
        {
            return;
        }
        moveCursor(px, py);
        if (direction < 0)
        {
            main->viewportZoomIn(true);
        }
        else
        {
            main->viewportZoomOut(true);
        }
        TownManager::updateLabels();
        StationManager::updateLabels();
    }

    static float distance(const Finger& a, const Finger& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    static void startTwoFinger()
    {
        _mode = Mode::twoFinger;
        _twoFingerMoved = false;
        _downTicks = SDL_GetTicks();
        _lastCentroidX = (_f1.x + _f2.x) / 2;
        _lastCentroidY = (_f1.y + _f2.y) / 2;
        _startX = _lastCentroidX;
        _startY = _lastCentroidY;
        _zoomBaseDistance = std::max(1.0f, distance(_f1, _f2));
        _pinchScale = 1.0f;
        _pinchPivotX = _lastCentroidX;
        _pinchPivotY = _lastCentroidY;
        _panRemainderX = 0;
        _panRemainderY = 0;
    }

    static bool isInteractive(WidgetType type)
    {
        switch (type)
        {
            // (wt_3 is mostly used for plain panels, so it doesn't count.)
            case WidgetType::slider:
            case WidgetType::wt_6:
            case WidgetType::tab:
            case WidgetType::buttonWithImage:
            case WidgetType::buttonWithAlternateImage:
            case WidgetType::buttonWithColour:
            case WidgetType::button:
            case WidgetType::buttonTableHeader:
            case WidgetType::textbox:
            case WidgetType::combobox:
            case WidgetType::checkbox:
                return true;
            default:
                return false;
        }
    }

    // Many of the game's buttons (e.g. a window's close box) are only ~10 px. If a touch lands on a
    // non-interactive part of a window, snap it to the nearest button within a few pixels.
    static Ui::Point findTouchTarget(Ui::Window& w, Ui::Point p)
    {
        const auto hit = w.findWidgetAt(p.x, p.y);
        if (hit != kWidgetIndexNull && isInteractive(w.widgets[hit].type))
        {
            return p;
        }
        const int32_t maxDistance = (hit != kWidgetIndexNull && w.widgets[hit].type == WidgetType::caption) ? kCaptionTargetExpand : kTouchTargetExpand;

        int32_t bestDistance = maxDistance + 1;
        Ui::Point best = p;
        for (WidgetIndex_t i = 0; i < static_cast<WidgetIndex_t>(w.widgets.size()); i++)
        {
            const auto& widget = w.widgets[i];
            if (!isInteractive(widget.type) || w.isDisabled(i) || widget.hidden)
            {
                continue;
            }
            const int32_t left = w.x + widget.left;
            const int32_t right = w.x + widget.right;
            const int32_t top = w.y + widget.top;
            const int32_t bottom = w.y + widget.bottom;
            const int32_t dx = p.x < left ? left - p.x : (p.x > right ? p.x - right : 0);
            const int32_t dy = p.y < top ? top - p.y : (p.y > bottom ? p.y - bottom : 0);
            const int32_t d = std::max(dx, dy);
            if (d < bestDistance)
            {
                bestDistance = d;
                best = { std::clamp(p.x, left + 1, right - 1), std::clamp(p.y, top + 1, bottom - 1) };
            }
        }
        return best;
    }

    static void onFingerDown(const SDL_TouchFingerEvent& e)
    {
        float px = 0;
        float py = 0;
        toPixels(e.windowID, e.x, e.y, px, py);

        switch (_mode)
        {
            case Mode::none:
                break;

            case Mode::pending:
            case Mode::pan:
            case Mode::listScroll:
                if (e.fingerID != _f1.id)
                {
                    _f2 = { e.fingerID, px, py };
                    startTwoFinger();
                }
                return;

            case Mode::toolDrag:
                if (e.fingerID != _f1.id)
                {
                    mouseButton(_f1.x, _f1.y, 3);
                    _f2 = { e.fingerID, px, py };
                    startTwoFinger();
                }
                return;

            default:
                // Extra fingers while pressing a widget or after a long-press are ignored.
                return;
        }

        _f1 = { e.fingerID, px, py };
        _startX = px;
        _startY = py;
        _downTicks = SDL_GetTicks();
        _panRemainderX = 0;
        _panRemainderY = 0;
        _listRemainder = 0;

        const auto logical = toLogical(px, py);
        moveCursor(px, py);

        auto* w = WindowManager::findAt(logical);
        if (w == nullptr || w->type == WindowType::main)
        {
            _mode = Mode::pending;
            _target = Target::map;
            return;
        }

        const auto widgetIndex = w->findWidgetAt(logical.x, logical.y);
        if (widgetIndex != kWidgetIndexNull && w->widgets[widgetIndex].type == WidgetType::scrollview)
        {
            const auto scrollIndex = w->getScrollDataIndex(widgetIndex);
            constexpr auto scrollbars = ScrollFlags::hscrollbarVisible | ScrollFlags::vscrollbarVisible;
            if (w->scrollAreas[scrollIndex].hasFlags(scrollbars))
            {
                _mode = Mode::pending;
                _target = Target::list;
                return;
            }
        }

        // The user may have dismissed the keyboard (Android's back button does that) while the text
        // box keeps focus; touching the window brings it back.
        if (_textInputActive && Input::isFocused(w->type, w->number))
        {
            if (auto* sdlWindow = SDL_GetKeyboardFocus(); sdlWindow != nullptr && !SDL_ScreenKeyboardShown(sdlWindow))
            {
                SDL_StopTextInput(sdlWindow);
                SDL_StartTextInput(sdlWindow);
            }
        }

        // Buttons, window title bars, scrollbar thumbs, ...: behave like the left mouse button.
        _mode = Mode::uiPress;
        const auto target = findTouchTarget(*w, logical);
        _uiOffsetX = target.x - logical.x;
        _uiOffsetY = target.y - logical.y;
        uiButton(px, py, 1);
    }

    static void onFingerMotion(const SDL_TouchFingerEvent& e)
    {
        float px = 0;
        float py = 0;
        toPixels(e.windowID, e.x, e.y, px, py);

        if (_mode == Mode::twoFinger)
        {
            if (e.fingerID == _f1.id)
            {
                _f1.x = px;
                _f1.y = py;
            }
            else if (e.fingerID == _f2.id)
            {
                _f2.x = px;
                _f2.y = py;
            }
            else
            {
                return;
            }

            const float cx = (_f1.x + _f2.x) / 2;
            const float cy = (_f1.y + _f2.y) / 2;

            // Pan so the map stays under the fingers (the preview is scaled by _pinchScale).
            const float pdx = cx - _lastCentroidX;
            const float pdy = cy - _lastCentroidY;
            if (pdx != 0.0f || pdy != 0.0f)
            {
                panMainView(pdx / _pinchScale, pdy / _pinchScale);
            }
            _lastCentroidX = cx;
            _lastCentroidY = cy;
            if (std::hypot(cx - _startX, cy - _startY) > _slopPx)
            {
                _twoFingerMoved = true;
            }

            // Smooth pinch: the frame is scaled by the finger distance ratio; the game's (power of
            // two) zoom level changes whenever that ratio passes 2x or 0.5x.
            const float dist = std::max(1.0f, distance(_f1, _f2));
            float scale = dist / _zoomBaseDistance;
            while (scale >= 2.0f && canZoom(-1))
            {
                zoomAt(cx, cy, -1);
                _zoomBaseDistance *= 2.0f;
                scale /= 2.0f;
            }
            while (scale <= 0.5f && canZoom(1))
            {
                zoomAt(cx, cy, 1);
                _zoomBaseDistance /= 2.0f;
                scale *= 2.0f;
            }
            if (!canZoom(-1))
            {
                scale = std::min(scale, kPinchOverscroll);
            }
            if (!canZoom(1))
            {
                scale = std::max(scale, 1.0f / kPinchOverscroll);
            }
            if (std::abs(scale - 1.0f) > 0.05f)
            {
                _twoFingerMoved = true;
            }
            _pinchScale = scale;
            _pinchPivotX = cx;
            _pinchPivotY = cy;
            return;
        }

        if (e.fingerID != _f1.id)
        {
            return;
        }

        const float lastX = _f1.x;
        const float lastY = _f1.y;
        _f1.x = px;
        _f1.y = py;

        switch (_mode)
        {
            case Mode::pending:
            {
                if (std::hypot(px - _startX, py - _startY) < _slopPx)
                {
                    return;
                }
                invalidateIndicator();
                if (_target == Target::list && std::abs(px - _startX) > std::abs(py - _startY))
                {
                    // Sideways out of a list: drag and drop (e.g. a vehicle onto the sell button).
                    _mode = Mode::toolDrag;
                    mouseButton(_startX, _startY, 1);
                    const auto p = toLogical(px, py);
                    const auto start = toLogical(_startX, _startY);
                    Input::moveMouse(p.x, p.y, p.x - start.x, p.y - start.y);
                }
                else if (_target == Target::list)
                {
                    _mode = Mode::listScroll;
                    scrollList(py - _startY);
                }
                else if (Input::hasFlag(Input::Flags::toolActive))
                {
                    _mode = Mode::toolDrag;
                    mouseButton(_startX, _startY, 1);
                    const auto p = toLogical(px, py);
                    const auto start = toLogical(_startX, _startY);
                    Input::moveMouse(p.x, p.y, p.x - start.x, p.y - start.y);
                }
                else
                {
                    _mode = Mode::pan;
                    panMainView(px - _startX, py - _startY);
                }
                break;
            }
            case Mode::pan:
                panMainView(px - lastX, py - lastY);
                break;

            case Mode::listScroll:
                scrollList(py - lastY);
                break;

            case Mode::uiPress:
            {
                // Keep a snapped press on its button until the finger clearly moves away.
                if (std::hypot(px - _startX, py - _startY) > _slopPx)
                {
                    _uiOffsetX = 0;
                    _uiOffsetY = 0;
                }
                const auto p = toLogical(px, py);
                const auto last = toLogical(lastX, lastY);
                Input::moveMouse(p.x + _uiOffsetX, p.y + _uiOffsetY, p.x - last.x, p.y - last.y);
                break;
            }
            case Mode::toolDrag:
            {
                const auto p = toLogical(px, py);
                const auto last = toLogical(lastX, lastY);
                Input::moveMouse(p.x, p.y, p.x - last.x, p.y - last.y);
                break;
            }
            default:
                break;
        }
    }

    static void onFingerUp(const SDL_TouchFingerEvent& e)
    {
        float px = 0;
        float py = 0;
        toPixels(e.windowID, e.x, e.y, px, py);

        if (_mode == Mode::twoFinger)
        {
            if (e.fingerID != _f1.id && e.fingerID != _f2.id)
            {
                return;
            }
            const bool isTap = !_twoFingerMoved && SDL_GetTicks() - _downTicks < kTwoFingerTapMaxMs;
            if (isTap)
            {
                // Two-finger tap = right click (where the first finger was).
                mouseButton(_f1.x, _f1.y, 2);
                mouseButton(_f1.x, _f1.y, 4);
            }
            // Settle on the nearest zoom level.
            if (_pinchScale >= kPinchSnap && canZoom(-1))
            {
                zoomAt(_pinchPivotX, _pinchPivotY, -1);
            }
            else if (_pinchScale <= 1.0f / kPinchSnap && canZoom(1))
            {
                zoomAt(_pinchPivotX, _pinchPivotY, 1);
            }
            _pinchScale = 1.0f;
            _mode = Mode::twoFingerEnd;
            return;
        }

        if (_mode == Mode::twoFingerEnd)
        {
            _mode = Mode::none;
            return;
        }

        if (e.fingerID != _f1.id)
        {
            return;
        }

        switch (_mode)
        {
            case Mode::pending:
                // A tap: left click.
                invalidateIndicator();
                mouseButton(_startX, _startY, 1);
                mouseButton(_startX, _startY, 3);
                break;

            case Mode::uiPress:
                uiButton(px, py, 3);
                _uiOffsetX = 0;
                _uiOffsetY = 0;
                break;

            case Mode::toolDrag:
                mouseButton(px, py, 3);
                break;

            default:
                break;
        }
        _mode = Mode::none;
    }

    // Like WindowManager::closeTopmost(), but never closes the permanent parts of the screen
    // (toolbars, status panels, the title screen's logo/menu), some of which lack the sticky flags.
    static bool closeTopmostDialog()
    {
        for (auto i = WindowManager::count(); i-- > 0;)
        {
            auto* w = WindowManager::get(i);
            // Note: modal prompts (e.g. text input) are stickToFront, so that flag alone can't be used
            // to skip the permanent windows; those are listed below.
            if (w == nullptr || w->hasFlags(WindowFlags::stickToBack))
            {
                continue;
            }
            switch (w->type)
            {
                case WindowType::main:
                case WindowType::topToolbar:
                case WindowType::companyInfoPanel:
                case WindowType::timePanel:
                case WindowType::editorStepController:
                case WindowType::editorStatusLine:
                case WindowType::tooltip:
                case WindowType::mapTooltip:
                case WindowType::dragVehiclePart:
                case WindowType::titleMenu:
                case WindowType::titleExit:
                case WindowType::titleOptions:
                case WindowType::title_logo:
                case WindowType::openLocoVersion:
                case WindowType::progressBar:
                case WindowType::tutorial:
                case WindowType::networkStatus:
                    continue;
                default:
                    WindowManager::close(w);
                    return true;
            }
        }
        return false;
    }

    static void backButton()
    {
        // Same as Escape (cancel construction / tool), then close the topmost window, then offer
        // to quit (with a save prompt when in a game).
        if (auto* error = WindowManager::find(WindowType::error))
        {
            WindowManager::close(error);
            return;
        }
        if (Input::hasFlag(Input::Flags::toolActive))
        {
            if (!Windows::Vehicle::cancelVehicleTools())
            {
                ToolManager::toolCancel();
            }
            return;
        }
        if (WindowManager::find(WindowType::dropdown) != nullptr)
        {
            WindowManager::close(WindowType::dropdown, 0);
            return;
        }

        if (closeTopmostDialog())
        {
            return;
        }

        // On the title screen there is nothing to go back to; don't quit by accident (use Exit Game).
        if (SceneManager::isTitleMode())
        {
            return;
        }

        GameCommands::LoadSaveQuitGameArgs args{};
        args.loadQuitMode = LoadOrQuitMode::returnToTitlePrompt;
        args.saveMode = GameCommands::LoadSaveQuitGameArgs::SaveMode::promptSave;
        GameCommands::doCommand(args, GameCommands::Flags::apply);
    }

    bool handleEvent(const SDL_Event& e)
    {
        if (!isEnabled())
        {
            return false;
        }

        switch (e.type)
        {
            case SDL_EVENT_MOUSE_MOTION:
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
                // A real mouse (touch->mouse emulation is off); let the normal mouse code handle it.
                _touchActive = false;
                return false;
            case SDL_EVENT_FINGER_UP:
                _touchActive = true;
                onFingerUp(e.tfinger);
                return true;
            case SDL_EVENT_FINGER_DOWN:
                _touchActive = true;
                onFingerDown(e.tfinger);
                return true;
            case SDL_EVENT_FINGER_MOTION:
                onFingerMotion(e.tfinger);
                return true;
            case SDL_EVENT_FINGER_CANCELED:
                onFingerUp(e.tfinger);
                return true;
            case SDL_EVENT_KEY_DOWN:
                if (e.key.key == SDLK_AC_BACK)
                {
                    // The same press can reach us both as a key event from the surface and from the
                    // activity's back callback; act on it once.
                    static uint64_t lastBack = 0;
                    const auto now = SDL_GetTicks();
                    // A back press that dismissed the soft keyboard is not meant for the game.
                    const bool dismissedKeyboard = now - _keyboardLastVisible < 300;
                    if (!e.key.repeat && now - lastBack > 250 && !dismissedKeyboard)
                    {
                        lastBack = now;
                        backButton();
                    }
                    return true;
                }
                return false;
            case SDL_EVENT_KEY_UP:
                return e.key.key == SDLK_AC_BACK;
            default:
                return false;
        }
    }

    // Window moved up to stay visible above the soft keyboard, and by how much.
    static WindowType _liftedWindowType = WindowType::undefined;
    static WindowNumber_t _liftedWindowNumber = 0;
    static int32_t _liftedBy = 0;

    // Android doesn't tell SDL how tall the keyboard is; in landscape it typically covers the bottom
    // ~55-60% of the screen. Keep the focused text box within the top part.
    static constexpr float kVisibleFractionAboveKeyboard = 0.38f;

    static void liftAboveKeyboard(Window& w)
    {
        for (WidgetIndex_t i = 0; i < static_cast<WidgetIndex_t>(w.widgets.size()); i++)
        {
            if (!Input::isFocused(w.type, w.number, i))
            {
                continue;
            }
            const int32_t limit = static_cast<int32_t>(Ui::height() * kVisibleFractionAboveKeyboard) - 4;
            const int32_t widgetBottom = w.y + w.widgets[i].bottom;
            if (widgetBottom > limit)
            {
                const auto dy = limit - widgetBottom;
                w.move(0, static_cast<int16_t>(dy));
                _liftedWindowType = w.type;
                _liftedWindowNumber = w.number;
                _liftedBy += dy;
            }
            return;
        }
    }

    static void restoreLiftedWindow()
    {
        if (_liftedBy != 0)
        {
            if (auto* w = WindowManager::find(_liftedWindowType, _liftedWindowNumber))
            {
                w->move(0, static_cast<int16_t>(-_liftedBy));
            }
        }
        _liftedWindowType = WindowType::undefined;
        _liftedBy = 0;
    }

    // Show the soft keyboard while a text box has keyboard focus.
    static void updateTextInput()
    {
        bool wanted = false;
        Window* focused = nullptr;
        if (Input::hasFlag(Input::Flags::widgetFocused))
        {
            for (auto type : { WindowType::textInput, WindowType::fileBrowserPrompt, WindowType::buildVehicle, WindowType::objectSelection })
            {
                auto* w = WindowManager::find(type);
                if (w != nullptr && Input::isFocused(w->type, w->number))
                {
                    wanted = true;
                    focused = w;
                    break;
                }
            }
        }
        if (focused != nullptr)
        {
            liftAboveKeyboard(*focused);
        }
        if (wanted == _textInputActive)
        {
            return;
        }
        if (!wanted)
        {
            restoreLiftedWindow();
        }
        // There is only one window on Android, and it has keyboard focus while we are in the foreground.
        auto* window = SDL_GetKeyboardFocus();
        if (window == nullptr)
        {
            return;
        }
        if (wanted)
        {
            SDL_StartTextInput(window);
        }
        else
        {
            SDL_StopTextInput(window);
        }
        _textInputActive = wanted;
    }

    void update()
    {
        if (!isEnabled())
        {
            return;
        }

        if (_textInputActive)
        {
            if (auto* sdlWindow = SDL_GetKeyboardFocus(); sdlWindow != nullptr && SDL_ScreenKeyboardShown(sdlWindow))
            {
                _keyboardLastVisible = SDL_GetTicks();
            }
        }

        updateTextInput();

        if (_mode == Mode::pending)
        {
            const auto held = SDL_GetTicks() - _downTicks;
            if (held >= kLongPressIndicatorDelayMs)
            {
                _indicatorX = _startX;
                _indicatorY = _startY;
                invalidateIndicator();
            }
            if (held >= kLongPressMs)
            {
                // Long-press: right click.
                _mode = Mode::longPressed;
                mouseButton(_startX, _startY, 2);
                mouseButton(_startX, _startY, 4);
                hapticTick();
                _indicatorFlashStart = SDL_GetTicks();
                invalidateIndicator();
            }
        }
        else if (_indicatorFlashStart != 0)
        {
            invalidateIndicator();
            if (SDL_GetTicks() - _indicatorFlashStart > kIndicatorFlashMs)
            {
                _indicatorFlashStart = 0;
            }
        }
    }

    bool getPinchPreview(float& scale, float& pivotX, float& pivotY)
    {
        if (!isEnabled() || _mode != Mode::twoFinger || std::abs(_pinchScale - 1.0f) < 0.005f)
        {
            return false;
        }
        scale = _pinchScale;
        pivotX = _pinchPivotX;
        pivotY = _pinchPivotY;
        return true;
    }

    static void drawRing(Gfx::DrawingContext& ctx, Ui::Point c, int32_t r, int32_t thickness, PaletteIndex_t colour)
    {
        // A square "ring": cheap with the palette rect primitives and clearly visible.
        ctx.fillRect(c.x - r, c.y - r, c.x + r, c.y - r + thickness - 1, colour, Gfx::RectFlags::none);
        ctx.fillRect(c.x - r, c.y + r - thickness + 1, c.x + r, c.y + r, colour, Gfx::RectFlags::none);
        ctx.fillRect(c.x - r, c.y - r, c.x - r + thickness - 1, c.y + r, colour, Gfx::RectFlags::none);
        ctx.fillRect(c.x + r - thickness + 1, c.y - r, c.x + r, c.y + r, colour, Gfx::RectFlags::none);
    }

    void drawOverlay(Gfx::DrawingContext& drawingCtx)
    {
        if (!isEnabled())
        {
            return;
        }

        const auto now = SDL_GetTicks();
        const auto centre = toLogical(_indicatorX, _indicatorY);
        const auto white = Colours::getShade(Colour::white, 9);
        const auto black = PaletteIndex::black0;

        if (_mode == Mode::pending && now - _downTicks >= kLongPressIndicatorDelayMs)
        {
            // Ring shrinks towards the finger while a long-press is charging.
            const float t = std::clamp(static_cast<float>(now - _downTicks - kLongPressIndicatorDelayMs) / (kLongPressMs - kLongPressIndicatorDelayMs), 0.0f, 1.0f);
            const auto r = static_cast<int32_t>(16 - 9 * t);
            drawRing(drawingCtx, centre, r + 1, 3, black);
            drawRing(drawingCtx, centre, r, 1, white);
        }
        else if (_indicatorFlashStart != 0 && now - _indicatorFlashStart <= kIndicatorFlashMs)
        {
            // Right click fired.
            drawRing(drawingCtx, centre, 9, 4, black);
            drawRing(drawingCtx, centre, 8, 2, white);
            drawingCtx.fillRect(centre.x - 2, centre.y - 2, centre.x + 2, centre.y + 2, white, Gfx::RectFlags::none);
        }
    }
}
