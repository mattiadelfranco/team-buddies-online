package it.tbonline.battles;

import android.util.Log;
import java.io.IOException;
import org.libsdl.app.SDLActivity;

/** One battle on this phone, played on its screen or with a controller; when it is over the same one begins again. */
public class BattleActivity extends SDLActivity {
    /** The rules nest calls deeply: as much as main.cpp's raise_stack_limit asks for on the other systems. */
    private static final long GAME_STACK_BYTES = 64L << 20;
    private static final String DEFAULT_BATTLE = "players=1 map=6 cpus=3 again=1";

    /** Another battle than the usual one: adb shell am start -n it.tbonline.battles/.BattleActivity --es battle "players=1 map=8" */
    @Override
    protected String[] getArguments() {
        String asked = getIntent().getStringExtra("battle");
        return ("--battle-now " + (asked != null ? asked : DEFAULT_BATTLE)).split(" ");
    }

    /** SDL calls this in a thread that has the system's small stack: the game runs in one of ours, and SDL's waits for it. */
    @Override
    protected void main() {
        Thread game = new Thread(null, this::play, "Game", GAME_STACK_BYTES);
        game.start();
        try {
            game.join();
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
    }

    private void play() {
        try {
            GameFiles.putInPlace(this);
        } catch (IOException e) {
            Log.e("TeamBuddies", "the game's files can't be put in place", e);
            return;
        }
        nativeInitMainThread(); // the thread SDL answers to is this one
        super.main();
        nativeCleanupMainThread();
    }
}
