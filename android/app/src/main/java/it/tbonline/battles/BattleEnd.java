package it.tbonline.battles;

import android.content.Context;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;

/** The battle's exit code (shared/game_exit.h), which its process leaves for the launcher's before it ends. */
final class BattleEnd {
    private static final int CRASHED = 1;

    private BattleEnd() {}

    private static File file(Context context) {
        return new File(context.getCacheDir(), "battle-end");
    }

    static void forget(Context context) {
        file(context).delete();
    }

    static boolean isKnown(Context context) {
        return file(context).exists();
    }

    static void write(Context context, int code) {
        try (DataOutputStream out = new DataOutputStream(new FileOutputStream(file(context)))) {
            out.writeInt(code);
        } catch (IOException e) {
            forget(context); // then it reads as a crash
        }
    }

    static int read(Context context) {
        try (DataInputStream in = new DataInputStream(new FileInputStream(file(context)))) {
            return in.readInt();
        } catch (IOException e) {
            return CRASHED;
        }
    }
}
