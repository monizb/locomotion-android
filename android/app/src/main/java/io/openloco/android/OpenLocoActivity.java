package io.openloco.android;

import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.KeyEvent;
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

    @Override
    protected String[] getLibraries() {
        // SDL3 and all other dependencies are linked statically into libmain.so.
        return new String[] { "main" };
    }
}
