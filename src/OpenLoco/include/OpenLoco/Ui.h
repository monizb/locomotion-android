#pragma once

#include <OpenLoco/Engine/Ui/Point.hpp>
#include <string>
#include <vector>

namespace OpenLoco::Config
{
    enum class ScreenMode;
    struct Display;
    struct Resolution;
}

namespace OpenLoco::Ui
{
    struct Viewport;

    struct ScreenInfo
    {
        int16_t width;
        int16_t height;
        int16_t width_2;
        int16_t height_2;
        int16_t width_3;
        int16_t height_3;
    };

    enum class CursorId : uint8_t
    {
        pointer,
        blank,
        upArrow,
        upDownArrow,
        handPointer,
        busy,
        diagonalArrows,
        picker,
        plantTree,
        placeFountain,
        placeStatue,
        placeBench,
        crosshair,
        placeTrashBin,
        placeLantern,
        placeFence,
        placeFlowers,
        placePath,
        landTool,
        waterTool,
        placeHome,
        placeVolcano,
        footsteps,
        brush,
        placeBanner,
        openHand,
        dragHand,
        placeTrain,
        placeTrainAlt,
        placeBus,
        placeBusAlt,
        placeTruck,
        placeTruckAlt,
        placeTram,
        placeTramAlt,
        placePlane,
        placeShip,
        inwardArrows,
        placeTown,
        placeBuilding,
        placeFactory,
        bulldozerTool,
        placeSignal,
        placeHQ,
        placeStation,
    };

    constexpr uint8_t kNumCursors = 45;

    struct Resolution
    {
        int32_t width;
        int32_t height;
    };

    namespace ScaleFactor
    {
        const float min = 1.0f;
        const float max = 4.0f;
        const float step = 0.25f;
    };

    void* hwnd();

    int32_t width();
    int32_t height();
    bool isInitialized();

    void createWindow(const Config::Display& cfg);
    void initialise();
    void initialiseCursors();
    void disposeCursors();
    void setCursor(CursorId id);
    CursorId getCursor();
    Point getCursorPosScaled();
    Point getCursorPos();
    void setCursorPosScaled(int32_t scaledX, int32_t scaledY);
    void setCursorPos(int32_t x, int32_t y);
    void hideCursor();
    void showCursor();
    bool setRelativeMouseMode(bool enabled);
    void tick();
    void triggerResize();
    void render();
    void showMessageBox(const std::string& title, const std::string& message);
    Config::Resolution getResolution();
    Config::Resolution getDesktopResolution();
    bool setDisplayMode(Config::ScreenMode mode, Config::Resolution newResolution);
    bool setDisplayMode(Config::ScreenMode mode);
    void updateFullscreenResolutions();
    std::vector<Resolution> getFullscreenResolutions();
    Resolution getClosestResolution(int32_t inWidth, int32_t inHeight);
    void handleInput();
    void minimalHandleInput();
    void setWindowScaling(float newScaleFactor);
    void adjustWindowScale(float adjust_by);
    bool hasInputFocus();

    void windowPositionChanged(int32_t x, int32_t y);
    void windowSizeChanged(int32_t width, int32_t height);

    // The part of the OS window the game is drawn into, in window pixels (currently always the
    // whole window).
    struct RenderArea
    {
        int32_t x;
        int32_t y;
        int32_t width;
        int32_t height;
    };
    RenderArea getRenderArea();

    // Margins (in UI pixels) that windows docked to the screen edges should keep clear of, e.g. a
    // phone's rounded corners. All zero on desktop.
    struct SafeInsets
    {
        int32_t left;
        int32_t top;
        int32_t right;
        int32_t bottom;
    };
    SafeInsets getSafeInsets();

#ifdef __ANDROID__
    // Called from the Android UI thread with the screen edges that UI windows should keep clear of
    // (rounded corners). The map itself is still drawn full screen.
    void setSafeInsets(int32_t left, int32_t top, int32_t right, int32_t bottom);
    // Applies insets received since the last call (game thread).
    void applyPendingSafeInsets();
#endif

#if !(defined(__APPLE__) && defined(__MACH__))
    void toggleFullscreenDesktop();
#endif
}
