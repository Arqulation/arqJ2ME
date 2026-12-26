/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import java.util.Timer;
import java.util.TimerTask;

// The vibrator, on and off by turns
public final class Vibration extends TimerTask {
    private static Timer timer;
    private final int ms;

    private Vibration(int ms) {
        this.ms = ms;
    }

    public void run() {
        Phone.vibrate(ms);
    }

    public static synchronized void once(int ms) {
        if (timer != null) {
            timer.cancel();
            timer = null;
        }
        Phone.vibrate(ms);
    }

    public static synchronized void turns(int on, int off) {
        once(0);
        timer = new Timer();
        timer.schedule(new Vibration(on), 0, (long) on + off);
    }
}
