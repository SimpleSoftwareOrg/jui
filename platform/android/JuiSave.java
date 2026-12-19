package dev.jui.platform;

import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Context;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.provider.MediaStore;
import android.util.Log;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;

// A finished save (sdk_save_begin/write/end) arrives as a file in the app's cache; this copies it into Downloads: MediaStore on API 29
// and later, the app's own external Downloads folder on API 28. The cache file is removed either way.
final class JuiSave implements Runnable {
    private static final String[] MIMES = {"text/csv", "text/plain", "application/json", "application/octet-stream"};
    private static final int CHUNK = 8192;
    private final Context context;
    private final File source;
    private final String mime;

    private JuiSave(Context context, File source, String mime) {
        this.context = context;
        this.source = source;
        this.mime = mime;
    }

    static void publish(Context context, byte[] packed) {
        int kind = packed.length > 0 && packed[0] >= 0 && packed[0] < MIMES.length ? packed[0] : MIMES.length - 1;
        String path = new String(packed, 1, Math.max(0, packed.length - 1), StandardCharsets.UTF_8);
        new Thread(new JuiSave(context.getApplicationContext(), new File(path), MIMES[kind]), "jui-save").start();
    }

    @Override
    public void run() {
        try {
            if (Build.VERSION.SDK_INT >= 29) {
                toMediaStore();
            } else {
                toAppDownloads();
            }
            Log.i("jui", "saved to Downloads: " + source.getName());
        } catch (IOException | RuntimeException failure) {
            Log.w("jui", "save not copied to Downloads: " + failure);
        } finally {
            if (!source.delete()) {
                Log.w("jui", "save cache file not removed");
            }
        }
    }

    private void toMediaStore() throws IOException {
        ContentResolver resolver = context.getContentResolver();
        ContentValues values = new ContentValues();
        values.put(MediaStore.MediaColumns.DISPLAY_NAME, source.getName());
        values.put(MediaStore.MediaColumns.MIME_TYPE, mime);
        values.put(MediaStore.MediaColumns.IS_PENDING, 1);
        Uri item = resolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values);
        if (item == null) {
            throw new IOException("MediaStore refused the item");
        }
        try (OutputStream out = resolver.openOutputStream(item)) {
            copy(out);
        }
        values.clear();
        values.put(MediaStore.MediaColumns.IS_PENDING, 0);
        resolver.update(item, values, null, null);
    }

    private void toAppDownloads() throws IOException {
        File folder = context.getExternalFilesDir(Environment.DIRECTORY_DOWNLOADS);
        if (folder == null || (!folder.isDirectory() && !folder.mkdirs())) {
            throw new IOException("no external Downloads folder");
        }
        try (OutputStream out = new FileOutputStream(new File(folder, source.getName()))) {
            copy(out);
        }
    }

    private void copy(OutputStream out) throws IOException {
        if (out == null) {
            throw new IOException("no output stream");
        }
        byte[] buffer = new byte[CHUNK];
        try (InputStream in = new FileInputStream(source)) {
            for (int count = in.read(buffer); count > 0; count = in.read(buffer)) {
                out.write(buffer, 0, count);
            }
        }
    }
}
