package it.tbonline.battles;

import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.os.Binder;
import android.os.IBinder;

/**
 * A service that does nothing: the launcher and the battle are two processes of which one is out of sight, and the system stops or
 * freezes such a one unless the other holds on to a service of it. Who holds it also hears when its process ends.
 */
public abstract class Alive extends Service {
    public static final class OfLauncher extends Alive {}

    public static final class OfBattle extends Alive {}

    private final IBinder nothing = new Binder();

    @Override
    public IBinder onBind(Intent intent) {
        return nothing;
    }

    static void hold(Context from, Class<? extends Alive> which, ServiceConnection connection) {
        from.bindService(new Intent(from, which), connection, Context.BIND_AUTO_CREATE | Context.BIND_IMPORTANT);
    }
}
