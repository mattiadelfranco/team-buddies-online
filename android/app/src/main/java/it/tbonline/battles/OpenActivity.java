package it.tbonline.battles;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;

/**
 * What the app's icon opens: the launcher, or what is open already. An installer's "Open" and the icon are not the same to Android, which
 * would put a second launcher over the first, and SDL ends the program when its Activity is made twice.
 */
public class OpenActivity extends Activity {
    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (isTaskRoot()) startActivity(new Intent(this, LauncherActivity.class).addFlags(Intent.FLAG_ACTIVITY_NO_ANIMATION));
        finish(); // over a launcher or a battle: that one shows again
    }
}
