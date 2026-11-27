package io.openloco.android;

import android.app.Activity;
import android.content.ContentResolver;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.util.Log;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.ProgressBar;
import android.widget.TextView;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.List;

/**
 * Entry point. Starts the game if the original Locomotion files are installed, otherwise shows a
 * screen that imports them from a folder chosen with the Storage Access Framework.
 */
public class LauncherActivity extends Activity {
    private static final String TAG = OpenLocoActivity.TAG;
    private static final int REQUEST_PICK_FOLDER = 1;
    private static final long SPACE_MARGIN_BYTES = 50L * 1024 * 1024;

    private Button mButton;
    private ProgressBar mProgress;
    private TextView mStatus;
    private volatile boolean mImporting;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        if (GameFiles.isInstalled(this)) {
            startGame();
            return;
        }

        setContentView(R.layout.activity_launcher);
        mButton = findViewById(R.id.import_button);
        mProgress = findViewById(R.id.import_progress);
        mStatus = findViewById(R.id.import_status);
        TextView hint = findViewById(R.id.import_hint);
        hint.setText(getString(R.string.import_hint, GameFiles.installDir(this).getAbsolutePath()));

        mButton.setOnClickListener(v -> pickFolder());
    }

    @Override
    protected void onResume() {
        super.onResume();
        // The files may have been pushed with adb while this screen was open.
        if (!mImporting && GameFiles.isInstalled(this)) {
            startGame();
        }
    }

    private void startGame() {
        // OpenLocoActivity is singleTask: this brings an already running game to the front instead
        // of creating a second instance (SDL supports only one activity per process).
        startActivity(new Intent(this, OpenLocoActivity.class));
        finish();
    }

    private void pickFolder() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        startActivityForResult(intent, REQUEST_PICK_FOLDER);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQUEST_PICK_FOLDER || resultCode != RESULT_OK || data == null || data.getData() == null) {
            return;
        }
        Uri tree = data.getData();
        mImporting = true;
        mButton.setEnabled(false);
        mStatus.setText(R.string.import_checking);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread(() -> runImport(tree), "OpenLocoImport").start();
    }

    // ------------------------------------------------------------------------------------------
    // Import (background thread)
    // ------------------------------------------------------------------------------------------

    private static final class Entry {
        final String docId;
        final String name;
        final String mimeType;
        final long size;

        Entry(String docId, String name, String mimeType, long size) {
            this.docId = docId;
            this.name = name;
            this.mimeType = mimeType;
            this.size = size;
        }

        boolean isDir() {
            return Document.MIME_TYPE_DIR.equals(mimeType);
        }
    }

    private static final class FileToCopy {
        final String docId;
        final String relativePath;
        final long size;

        FileToCopy(String docId, String relativePath, long size) {
            this.docId = docId;
            this.relativePath = relativePath;
            this.size = size;
        }
    }

    private static final class ImportException extends Exception {
        ImportException(String message) {
            super(message);
        }
    }

    private void runImport(Uri tree) {
        try {
            ContentResolver resolver = getContentResolver();
            String rootId = DocumentsContract.getTreeDocumentId(tree);

            String gameRoot = findGameRoot(resolver, tree, rootId, 0);
            if (gameRoot == null) {
                if (findChild(listChildren(resolver, tree, rootId), "g1.dat") != null) {
                    throw new ImportException(getString(R.string.import_err_picked_data));
                }
                throw new ImportException(getString(R.string.import_err_not_found));
            }

            List<FileToCopy> files = new ArrayList<>();
            List<Entry> rootChildren = listChildren(resolver, tree, gameRoot);
            for (String required : GameFiles.REQUIRED_DIRS) {
                Entry dir = findChild(rootChildren, required);
                if (dir != null && dir.isDir()) {
                    collectFiles(resolver, tree, dir.docId, dir.name, files);
                }
            }
            long total = 0;
            for (FileToCopy f : files) {
                total += f.size;
            }

            File dest = GameFiles.installDir(this);
            File parent = dest.getParentFile();
            parent.mkdirs();
            long available = parent.getUsableSpace();
            if (available < total + SPACE_MARGIN_BYTES) {
                throw new ImportException(getString(R.string.import_err_space,
                    (int) ((total + SPACE_MARGIN_BYTES) >> 20), (int) (available >> 20)));
            }

            // Copy into a temporary folder and swap it in at the end, so an interrupted import
            // never leaves a half-copied install that looks valid.
            File tmp = new File(parent, "locomotion.importing");
            deleteRecursively(tmp);
            long start = System.currentTimeMillis();
            copyFiles(resolver, tree, files, tmp, total);
            deleteRecursively(dest);
            if (!tmp.renameTo(dest)) {
                throw new IOException("Could not move " + tmp + " to " + dest);
            }
            Log.i(TAG, "Imported " + files.size() + " files (" + (total >> 20) + " MB) in "
                + (System.currentTimeMillis() - start) + " ms");

            runOnUiThread(() -> {
                mStatus.setText(R.string.import_done);
                startGame();
            });
        } catch (Exception e) {
            Log.e(TAG, "Import failed", e);
            String message = e instanceof ImportException
                ? e.getMessage()
                : getString(R.string.import_err_copy, String.valueOf(e.getMessage()));
            runOnUiThread(() -> {
                mImporting = false;
                mProgress.setVisibility(View.GONE);
                mStatus.setText(message);
                mButton.setEnabled(true);
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            });
        }
    }

    /**
     * Finds the folder containing Data/g1.DAT: the picked folder itself, or up to two levels
     * below it (e.g. when the user picks "common" or the folder that holds "Locomotion").
     */
    private String findGameRoot(ContentResolver resolver, Uri tree, String docId, int depth) {
        List<Entry> children = listChildren(resolver, tree, docId);
        Entry data = findChild(children, "Data");
        if (data != null && data.isDir() && findChild(listChildren(resolver, tree, data.docId), "g1.dat") != null) {
            return docId;
        }
        if (depth >= 2) {
            return null;
        }
        for (Entry child : children) {
            if (child.isDir()) {
                String found = findGameRoot(resolver, tree, child.docId, depth + 1);
                if (found != null) {
                    return found;
                }
            }
        }
        return null;
    }

    private void collectFiles(ContentResolver resolver, Uri tree, String docId, String relativePath, List<FileToCopy> out) {
        for (Entry child : listChildren(resolver, tree, docId)) {
            String path = relativePath + "/" + child.name;
            if (child.isDir()) {
                collectFiles(resolver, tree, child.docId, path, out);
            } else {
                out.add(new FileToCopy(child.docId, path, Math.max(0, child.size)));
            }
        }
    }

    private void copyFiles(ContentResolver resolver, Uri tree, List<FileToCopy> files, File destRoot, long total) throws IOException {
        byte[] buffer = new byte[256 * 1024];
        long copied = 0;
        long lastUpdate = 0;
        int totalMb = (int) Math.max(1, total >> 20);
        for (FileToCopy f : files) {
            File out = new File(destRoot, f.relativePath);
            out.getParentFile().mkdirs();
            Uri uri = DocumentsContract.buildDocumentUriUsingTree(tree, f.docId);
            try (InputStream in = resolver.openInputStream(uri); OutputStream os = new FileOutputStream(out)) {
                if (in == null) {
                    throw new IOException("Cannot open " + f.relativePath);
                }
                int n;
                while ((n = in.read(buffer)) > 0) {
                    os.write(buffer, 0, n);
                    copied += n;
                    long now = System.currentTimeMillis();
                    if (now - lastUpdate > 100) {
                        lastUpdate = now;
                        int permille = (int) (copied * 1000 / Math.max(1, total));
                        int copiedMb = (int) (copied >> 20);
                        String name = f.relativePath;
                        runOnUiThread(() -> {
                            mProgress.setVisibility(View.VISIBLE);
                            mProgress.setProgress(permille);
                            mStatus.setText(getString(R.string.import_copying, name, copiedMb, totalMb));
                        });
                    }
                }
            }
        }
    }

    private static List<Entry> listChildren(ContentResolver resolver, Uri tree, String parentDocId) {
        List<Entry> result = new ArrayList<>();
        Uri childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(tree, parentDocId);
        String[] projection = {
            Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE, Document.COLUMN_SIZE
        };
        try (Cursor c = resolver.query(childrenUri, projection, null, null, null)) {
            if (c != null) {
                while (c.moveToNext()) {
                    long size = c.isNull(3) ? 0 : c.getLong(3);
                    result.add(new Entry(c.getString(0), c.getString(1), c.getString(2), size));
                }
            }
        } catch (Exception e) {
            Log.w(TAG, "Could not list " + parentDocId, e);
        }
        return result;
    }

    private static Entry findChild(List<Entry> entries, String name) {
        for (Entry e : entries) {
            if (e.name != null && e.name.equalsIgnoreCase(name)) {
                return e;
            }
        }
        return null;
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
}
