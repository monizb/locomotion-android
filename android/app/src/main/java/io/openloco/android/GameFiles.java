package io.openloco.android;

import android.content.Context;

import java.io.File;

/**
 * Location of the user's original Locomotion files. Must match what the native side searches
 * (Platform::getLocoInstallSearchPaths: SDL_GetAndroidExternalStoragePath() + "/locomotion").
 */
final class GameFiles {
    /** Folders of the original game that OpenLoco needs. */
    static final String[] REQUIRED_DIRS = { "Data", "ObjData", "Scenarios" };

    private GameFiles() {}

    static File installDir(Context context) {
        File base = context.getExternalFilesDir(null);
        if (base == null) {
            base = context.getFilesDir();
        }
        return new File(base, "locomotion");
    }

    static boolean isInstalled(Context context) {
        File data = findChildIgnoreCase(installDir(context), "Data");
        return data != null && findChildIgnoreCase(data, "g1.dat") != null;
    }

    /** Android file systems may be case-sensitive while the original files have mixed case. */
    static File findChildIgnoreCase(File dir, String name) {
        File[] children = dir.listFiles();
        if (children == null) {
            return null;
        }
        for (File child : children) {
            if (child.getName().equalsIgnoreCase(name)) {
                return child;
            }
        }
        return null;
    }
}
