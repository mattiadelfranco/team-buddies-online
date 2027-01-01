package it.tbonline.battles;

import android.content.ComponentName;
import android.content.ServiceConnection;
import android.os.Build;
import android.os.Bundle;
import android.os.IBinder;
import android.view.DisplayCutout;
import android.view.RoundedCorner;
import android.view.View;
import android.view.WindowInsets;

/**
 * The game, for the battles that the launcher asks for. It gets ready out of sight: it has to be in front for a moment, to have a
 * window, then the launcher comes back until the battle has loaded. SDL's game/platform/sdl/battle_activity.cpp calls it.
 */
public class BattleActivity extends ProgramActivity {
    static final String ARGUMENTS = "arguments";

    private final ServiceConnection launcher = new ServiceConnection() {
        @Override
        public void onServiceConnected(ComponentName name, IBinder service) {}

        @Override
        public void onServiceDisconnected(ComponentName name) {}
    };
    private boolean behind; // the launcher is to be seen

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        View all = getWindow().getDecorView();
        all.setOnApplyWindowInsetsListener((view, insets) -> {
            tellScreenEdges(insets);
            return view.onApplyWindowInsets(insets);
        });
        Alive.hold(this, Alive.OfLauncher.class, launcher);
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (behind) toFront(LauncherActivity.class); // the player came back to the app while the game waits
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

    @Override
    protected String[] getArguments() {
        String[] asked = getIntent().getStringArrayExtra(ARGUMENTS);
        return asked != null ? asked : new String[0];
    }

    @Override
    protected void ended() {
        end(0);
        Runtime.getRuntime().halt(0);
    }

    // ---- called by the game, in its thread
    void inFront(boolean battle) {
        runOnUiThread(() -> {
            behind = !battle;
            covered(behind);
            toFront(battle ? BattleActivity.class : LauncherActivity.class);
        });
    }

    /** The process ends right after this. */
    void end(int code) {
        BattleEnd.write(this, code);
        finish();
    }
}
