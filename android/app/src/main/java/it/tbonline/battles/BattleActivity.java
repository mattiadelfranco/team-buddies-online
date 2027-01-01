package it.tbonline.battles;

import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.DisplayCutout;
import android.view.RoundedCorner;
import android.view.View;
import android.view.WindowInsets;
import java.io.IOException;
import org.libsdl.app.SDLActivity;

/** One battle on this phone, played on its screen or with a controller; when it is over the same one begins again. */
public class BattleActivity extends SDLActivity {
    /** The rules nest calls deeply: as much as main.cpp's raise_stack_limit asks for on the other systems. */
    private static final long GAME_STACK_BYTES = 64L << 20;
    private static final String DEFAULT_BATTLE = "players=1 map=6 cpus=3 again=1";

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        View all = getWindow().getDecorView();
        all.setOnApplyWindowInsetsListener((view, insets) -> {
            tellScreenEdges(insets);
            return view.onApplyWindowInsets(insets);
        });
    }

    /** What the camera and the rounded corners cover. A rounded corner hides nothing of a box that is this part of its radius from both sides. */
    private static void tellScreenEdges(WindowInsets insets) {
        final double CORNER_PART = 1 - Math.sqrt(0.5);
        int left = 0, top = 0, right = 0, bottom = 0, radius = 0;
        if (Build.VERSION.SDK_INT >= 28) {
            DisplayCutout cutout = insets.getDisplayCutout();
            if (cutout != null) {
                left = cutout.getSafeInsetLeft();
                top = cutout.getSafeInsetTop();
                right = cutout.getSafeInsetRight();
                bottom = cutout.getSafeInsetBottom();
            }
        }
        if (Build.VERSION.SDK_INT >= 31)
            for (int place : new int[] {RoundedCorner.POSITION_TOP_LEFT, RoundedCorner.POSITION_TOP_RIGHT,
                    RoundedCorner.POSITION_BOTTOM_RIGHT, RoundedCorner.POSITION_BOTTOM_LEFT}) {
                RoundedCorner corner = insets.getRoundedCorner(place);
                if (corner != null) radius = Math.max(radius, corner.getRadius());
            }
        int corners = (int) Math.ceil(radius * CORNER_PART);
        nativeScreenEdges(Math.max(left, corners), Math.max(top, corners), Math.max(right, corners), Math.max(bottom, corners));
    }

    /** In the game: platform_sdl.cpp. */
    private static native void nativeScreenEdges(int left, int top, int right, int bottom);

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
