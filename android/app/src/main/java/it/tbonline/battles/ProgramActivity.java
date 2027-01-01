package it.tbonline.battles;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup.LayoutParams;
import android.widget.FrameLayout;
import android.widget.ProgressBar;
import java.io.IOException;
import org.libsdl.app.SDLActivity;

/** What the launcher and the battle have in common: a program of ours that SDL starts, with a cover over it until it has something to show. */
public abstract class ProgramActivity extends SDLActivity {
    /** The rules nest calls deeply: as much as main.cpp's raise_stack_limit asks for on the other systems. */
    private static final long STACK_BYTES = 64L << 20;

    private View cover;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        FrameLayout night = new FrameLayout(this);
        night.setBackgroundColor(getColor(R.color.night));
        night.addView(new ProgressBar(this), new FrameLayout.LayoutParams(LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT, Gravity.CENTER));
        addContentView(night, new LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT));
        cover = night;
    }

    void covered(boolean is) {
        cover.setVisibility(is ? View.VISIBLE : View.GONE);
    }

    /** SDL calls this in a thread that has the system's small stack: the program runs in one of ours, and SDL's waits for it. */
    @Override
    protected void main() {
        Thread program = new Thread(null, this::play, "Program", STACK_BYTES);
        program.start();
        try {
            program.join();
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
        begins();
        super.main();
        ended();
        nativeCleanupMainThread();
    }

    /** In the program's thread, before and after it. */
    protected void begins() {}

    protected void ended() {}

    /** The other one of the two to the front, or this one. They are in one task: nothing opens twice. */
    void toFront(Class<? extends Activity> which) {
        startActivity(new Intent(this, which).addFlags(Intent.FLAG_ACTIVITY_REORDER_TO_FRONT | Intent.FLAG_ACTIVITY_NO_ANIMATION));
    }
}
