package io.openloco.android;

import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.KeyEvent;
import android.view.RoundedCorner;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.window.OnBackInvokedDispatcher;

import org.libsdl.app.SDLActivity;

/**
 * Hosts OpenLoco (libmain.so) via SDL3's Java glue.
 *
 * SDL drives the native lifecycle: when the activity is paused it queues
 * SDL_EVENT_WILL_ENTER_BACKGROUND (the game autosaves on it) and then blocks the game thread
 * until the activity is resumed.
 */
public class OpenLocoActivity extends SDLActivity {
    static final String TAG = "OpenLoco";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // The engine needs real files on disk; extract the bundled data before SDL starts
        // the native thread.
        try {
            AssetExtractor.extractIfNeeded(this, "data", getFilesDir());
        } catch (Exception e) {
            Log.e(TAG, "Failed to extract bundled OpenLoco data", e);
        }

        super.onCreate(savedInstanceState);

        // Don't let the screen dim while playing.
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        // Keep the toolbars and panels out of the rounded screen corners.
        View decor = getWindow().getDecorView();
        decor.setOnApplyWindowInsetsListener((v, insets) -> {
            sendSafeInsets(insets);
            return v.onApplyWindowInsets(insets);
        });

        // Back is a game action (cancel tool / close window / quit prompt), never "leave the app".
        // SDL only sees it as a key while its surface has focus; while text input is enabled the
        // back event reaches the activity instead, so forward it from here too.
        if (Build.VERSION.SDK_INT >= 33) {
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                OnBackInvokedDispatcher.PRIORITY_DEFAULT, this::sendBackToGame);
        }
    }

    @Override
    @SuppressWarnings("deprecation")
    public void onBackPressed() {
        sendBackToGame();
    }

    private void sendBackToGame() {
        if (SDLActivity.mBrokenLibraries) {
            super.onBackPressed();
            return;
        }
        SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_BACK);
        SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_BACK);
    }

    private int mLastInsetLeft = -1, mLastInsetTop = -1, mLastInsetRight = -1, mLastInsetBottom = -1;

    private void sendSafeInsets(WindowInsets insets) {
        // Only the rounded corners: the game draws full screen (including under the camera
        // cutout, which sits mid-edge, away from the corner-docked toolbars).
        int left = 0, top = 0, right = 0, bottom = 0;
        if (Build.VERSION.SDK_INT >= 31) {
            // A UI element in a corner stays fully visible if it is inset from both edges by
            // r * (1 - 1/sqrt(2)) ~= 0.3 r, where r is the corner radius.
            int radius = 0;
            for (int position : new int[] { RoundedCorner.POSITION_TOP_LEFT, RoundedCorner.POSITION_TOP_RIGHT,
                    RoundedCorner.POSITION_BOTTOM_LEFT, RoundedCorner.POSITION_BOTTOM_RIGHT }) {
                RoundedCorner corner = insets.getRoundedCorner(position);
                if (corner != null) {
                    radius = Math.max(radius, corner.getRadius());
                }
            }
            int margin = (int) Math.ceil(radius * 0.3);
            left = Math.max(left, margin);
            top = Math.max(top, margin);
            right = Math.max(right, margin);
            bottom = Math.max(bottom, margin);
        }
        if (left == mLastInsetLeft && top == mLastInsetTop && right == mLastInsetRight && bottom == mLastInsetBottom) {
            return;
        }
        mLastInsetLeft = left;
        mLastInsetTop = top;
        mLastInsetRight = right;
        mLastInsetBottom = bottom;
        Log.i(TAG, "Safe insets: left " + left + ", top " + top + ", right " + right + ", bottom " + bottom);
        if (!SDLActivity.mBrokenLibraries) {
            try {
                nativeSetSafeInsets(left, top, right, bottom);
            } catch (UnsatisfiedLinkError e) {
                Log.w(TAG, "nativeSetSafeInsets unavailable", e);
            }
        }
    }

    private static native void nativeSetSafeInsets(int left, int top, int right, int bottom);

    @Override
    protected String[] getLibraries() {
        // SDL3 and all other dependencies are linked statically into libmain.so.
        return new String[] { "main" };
    }
}
