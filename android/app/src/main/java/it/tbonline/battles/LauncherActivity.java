package it.tbonline.battles;

import android.app.ActivityManager;
import android.content.ComponentName;
import android.content.Intent;
import android.content.ServiceConnection;
import android.database.Cursor;
import android.net.Uri;
import android.os.IBinder;
import android.os.Process;
import android.provider.OpenableColumns;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/** The launcher (launcher/phone). It starts the battle, which is the other Activity in a process of its own, and hears how it ended. */
public class LauncherActivity extends ProgramActivity {
    private static final int BATTLE = 7001; // startActivityForResult's number, for finishActivity
    private static final String TAG = "TeamBuddies";

    private static LauncherActivity open;
    private static boolean battleRuns;

    private final ServiceConnection battle = new ServiceConnection() {
        @Override
        public void onServiceConnected(ComponentName name, IBinder service) {}

        @Override
        public void onServiceDisconnected(ComponentName name) { // its process is gone
            unbindService(this); // or the system would start it again
            finishActivity(BATTLE);
            battleRuns = false;
            nativeBattleEnded(BattleEnd.read(LauncherActivity.this));
        }
    };

    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "launcher"};
    }

    @Override
    protected void begins() {
        open = this;
        nativeHere(Web.class);
        linkProgram();
        runOnUiThread(() -> covered(false));
    }

    /** The program for what the game does without a window, by the name the launcher looks for beside the game's files. */
    private void linkProgram() {
        File link = new File(getFilesDir(), "TeamBuddiesEU"); // app.cpp, game_name
        try {
            link.delete(); // the package's folder changes with every version
            Os.symlink(getApplicationInfo().nativeLibraryDir + "/libheadless.so", link.getPath());
        } catch (ErrnoException e) {
            Log.e(TAG, "no link to the game", e);
        }
    }

    // ---- called by launcher/phone/android/system_android.cpp, in its threads
    static void startBattle(String[] arguments) {
        open.runOnUiThread(() -> {
            BattleEnd.forget(open);
            battleRuns = true;
            Alive.hold(open, Alive.OfBattle.class, open.battle);
            Intent intent = new Intent(open, BattleActivity.class).addFlags(Intent.FLAG_ACTIVITY_NO_ANIMATION);
            open.startActivityForResult(intent.putExtra(BattleActivity.ARGUMENTS, arguments), BATTLE);
        });
    }

    static void showBattle() {
        open.runOnUiThread(() -> {
            if (battleRuns && open.hasWindowFocus() && !BattleEnd.isKnown(open)) open.toFront(BattleActivity.class);
        });
    }

    static void showLauncher() {
        open.runOnUiThread(() -> {
            if (!open.hasWindowFocus()) open.toFront(LauncherActivity.class);
        });
    }

    static void stopBattle() {
        ActivityManager manager = open.getSystemService(ActivityManager.class);
        for (ActivityManager.RunningAppProcessInfo one : manager.getRunningAppProcesses())
            if (one.processName.endsWith(":game")) Process.killProcess(one.pid);
    }

    /** What the system's file chooser gave, copied under its own name where the launcher can read it; null: it can't be. */
    static String chosenFile(String uri) {
        Uri from = Uri.parse(uri);
        String name = null;
        try (Cursor about = open.getContentResolver().query(from, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (about != null && about.moveToFirst()) name = about.getString(0);
        }
        File folder = new File(open.getCacheDir(), "chosen");
        folder.mkdirs();
        File to = new File(folder, name == null ? "map.tbmap" : new File(name).getName());
        try (InputStream in = open.getContentResolver().openInputStream(from); OutputStream out = new FileOutputStream(to)) {
            byte[] part = new byte[1 << 16];
            for (int n; (n = in.read(part)) > 0; ) out.write(part, 0, n);
            return to.getPath();
        } catch (IOException e) {
            Log.e(TAG, "the chosen file can't be read", e);
            return null;
        }
    }

    private static native void nativeHere(Class<?> web);

    private static native void nativeBattleEnded(int code);
}
