package io.openloco.android;

import android.os.Bundle;
import android.util.Log;
import android.view.WindowManager;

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
    }

    @Override
    protected String[] getLibraries() {
        // SDL3 and all other dependencies are linked statically into libmain.so.
        return new String[] { "main" };
    }
}
