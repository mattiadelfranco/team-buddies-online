package it.tbonline.battles;

import android.content.Context;
import android.content.pm.PackageManager;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.Collections;
import java.util.HashSet;
import java.util.Set;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

/**
 * What comes with the game, from the package into the app's own folder: the game reads plain files beside itself.
 * Once for each package that is installed.
 */
final class GameFiles {
    private static final String IN_PACKAGE = "assets/game/";
    private static final String SETTINGS = "teambuddies.ini";

    private GameFiles() {}

    static void putInPlace(Context context) throws IOException {
        File folder = context.getFilesDir();
        File done = new File(folder, "files-of-" + installedAt(context));
        if (done.exists()) return;
        File[] there = folder.listFiles((in, name) -> name.startsWith("files-of-"));
        if (there != null) for (File old : there) delete(old);

        byte[] buffer = new byte[1 << 16];
        try (ZipFile apk = new ZipFile(context.getApplicationInfo().sourceDir)) {
            Set<String> ours = new HashSet<>(); // the folders that the version before had too: the player's own stay
            for (ZipEntry entry : Collections.list(apk.entries())) {
                String name = entry.getName();
                if (name.startsWith(IN_PACKAGE) && name.indexOf('/', IN_PACKAGE.length()) > 0)
                    ours.add(name.substring(IN_PACKAGE.length(), name.indexOf('/', IN_PACKAGE.length())));
            }
            for (String name : ours) if (new File(folder, name).exists()) delete(new File(folder, name));
            for (ZipEntry entry : Collections.list(apk.entries())) {
                if (!entry.getName().startsWith(IN_PACKAGE) || entry.isDirectory()) continue;
                File file = new File(folder, entry.getName().substring(IN_PACKAGE.length()));
                if (file.getName().equals(SETTINGS) && file.exists()) continue; // the player's by now
                File parent = file.getParentFile();
                if (!parent.isDirectory() && !parent.mkdirs()) throw new IOException("no folder " + parent);
                try (InputStream in = apk.getInputStream(entry); OutputStream out = new FileOutputStream(file)) {
                    for (int n; (n = in.read(buffer)) > 0; ) out.write(buffer, 0, n);
                }
            }
        }
        if (!done.createNewFile()) throw new IOException("no file " + done);
    }

    private static long installedAt(Context context) throws IOException {
        try {
            return context.getPackageManager().getPackageInfo(context.getPackageName(), 0).lastUpdateTime;
        } catch (PackageManager.NameNotFoundException e) {
            throw new IOException(e);
        }
    }

    private static void delete(File file) throws IOException {
        File[] inside = file.listFiles();
        if (inside != null) for (File f : inside) delete(f);
        if (!file.delete()) throw new IOException("can't delete " + file);
    }
}
