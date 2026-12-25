package org.pokeplatinum.port;

import android.app.Activity;
import android.app.ActivityOptions;
import android.content.Intent;
import android.os.Bundle;
import android.view.Display;

/**
 * What the launcher starts: it opens the game (PlatinumActivity) and is gone.
 *
 * A dual-screen handheld's launcher can be on the second display and starts apps there;
 * the game's own window belongs on the main one, with the DS's touch screen on the second.
 */
public class StartActivity extends Activity {
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        Intent game = new Intent(this, PlatinumActivity.class);
        game.setAction(Intent.ACTION_MAIN);
        game.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        try {
            startActivity(game, ActivityOptions.makeBasic().setLaunchDisplayId(Display.DEFAULT_DISPLAY).toBundle());
        } catch (SecurityException e) {
            startActivity(game); // the system keeps it on this display
        }
        finish();
    }
}
