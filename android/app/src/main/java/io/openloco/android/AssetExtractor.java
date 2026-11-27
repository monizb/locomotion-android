package io.openloco.android;

import android.content.Context;
import android.content.pm.PackageInfo;
import android.content.res.AssetManager;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;

/** Copies a folder from the APK's assets to internal storage once per installed APK version. */
final class AssetExtractor {
    private AssetExtractor() {}

    static void extractIfNeeded(Context context, String assetDir, File targetParent) throws Exception {
        File target = new File(targetParent, assetDir);
        File marker = new File(targetParent, assetDir + ".version");

        PackageInfo info = context.getPackageManager().getPackageInfo(context.getPackageName(), 0);
        String version = info.versionName + "/" + info.lastUpdateTime;

        if (target.isDirectory() && marker.isFile() && version.equals(readFile(marker))) {
            return;
        }

        long start = System.currentTimeMillis();
        deleteRecursively(target);
        int count = copyAssetDir(context.getAssets(), assetDir, target);
        writeFile(marker, version);
        Log.i(OpenLocoActivity.TAG, "Extracted " + count + " bundled files to " + target
            + " in " + (System.currentTimeMillis() - start) + " ms");
    }

    private static int copyAssetDir(AssetManager assets, String path, File dest) throws IOException {
        String[] children = assets.list(path);
        if (children == null || children.length == 0) {
            // A file (AssetManager.list returns an empty array for files).
            dest.getParentFile().mkdirs();
            try (InputStream in = assets.open(path); OutputStream out = new FileOutputStream(dest)) {
                byte[] buf = new byte[64 * 1024];
                int n;
                while ((n = in.read(buf)) > 0) {
                    out.write(buf, 0, n);
                }
            }
            return 1;
        }
        dest.mkdirs();
        int count = 0;
        for (String child : children) {
            count += copyAssetDir(assets, path + "/" + child, new File(dest, child));
        }
        return count;
    }

    private static void deleteRecursively(File f) {
        File[] children = f.listFiles();
        if (children != null) {
            for (File c : children) {
                deleteRecursively(c);
            }
        }
        f.delete();
    }

    private static String readFile(File f) throws IOException {
        try (InputStream in = new java.io.FileInputStream(f)) {
            byte[] data = new byte[(int) f.length()];
            int off = 0;
            while (off < data.length) {
                int n = in.read(data, off, data.length - off);
                if (n < 0) break;
                off += n;
            }
            return new String(data, 0, off, StandardCharsets.UTF_8);
        }
    }

    private static void writeFile(File f, String s) throws IOException {
        try (OutputStream out = new FileOutputStream(f)) {
            out.write(s.getBytes(StandardCharsets.UTF_8));
        }
    }
}
