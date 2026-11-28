#pragma once

#include <SDL3/SDL_events.h>

namespace OpenLoco::Gfx
{
    class DrawingContext;
}

// Touch-screen gestures, translated into the mouse / viewport input the game already understands.
// Only enabled on touch-first platforms (Android); elsewhere SDL's default touch->mouse emulation
// is left untouched.
//
//   UI widgets          one finger acts as the left mouse button (press, drag, release)
//   Lists (scrollviews) tap = click, vertical drag = scroll, sideways drag = drag and drop,
//                       long-press = right click
//   Map                 tap = click, long-press = right click, drag = pan the view
//                       (with a tool active, drag = left-drag, e.g. for area/terraform tools)
//   Anywhere            two-finger drag = pan, pinch = zoom, two-finger tap = right click
namespace OpenLoco::Input::Touch
{
    bool isEnabled();

    // True while the last pointer input came from the touch screen (not a real mouse). The game's
    // cursor then has no SDL mouse behind it: cursor warping / relative mode must not be used.
    bool isTouchActive();

    // Call before SDL_Init(SDL_INIT_VIDEO).
    void configureHints();

    // Returns true if the event was a touch event and has been handled.
    bool handleEvent(const SDL_Event& e);

    // Once per input poll: long-press timer and soft keyboard visibility.
    void update();

    // While pinching: how much to scale the last frame and around which point (render-area pixels).
    bool getPinchPreview(float& scale, float& pivotX, float& pivotY);

    // Draws the long-press indicator on top of the frame.
    void drawOverlay(Gfx::DrawingContext& drawingCtx);
}
