/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import java.io.IOException;
import javax.microedition.io.ConnectionNotFoundException;
import javax.microedition.sensor.Data;
import javax.microedition.sensor.DataListener;
import javax.microedition.sensor.SensorConnection;
import javax.microedition.sensor.SensorInfo;

public final class TiltConnection implements SensorConnection, Runnable {
    private static int open;

    private final Tilt sensor;
    private boolean closed;
    private DataListener listener;
    private int size;
    private long period;
    private boolean timed, uncertain, valid;
    private Thread teller;            // the one that measures for the listener

    public TiltConnection(String url) throws IOException {
        SensorInfo[] found = Tilt.find(url);
        if (found.length == 0) {
            throw new ConnectionNotFoundException(url);
        }
        sensor = (Tilt) found[0];
        count(1);
    }

    // The right stick tilts the phone while there's any open
    private static synchronized void count(int more) {
        open += more;
        Phone.sensing(open > 0);
    }

    public SensorInfo getSensorInfo() {
        return sensor;
    }

    public int[] getErrorCodes() {
        return new int[0];
    }

    public String getErrorText(int errorCode) {
        throw new IllegalArgumentException();
    }

    public synchronized int getState() {
        return closed ? STATE_CLOSED : listener != null ? STATE_LISTENING : STATE_OPENED;
    }

    private static void check(int size, long period) {
        if (size < 1 && period < 1 || size > Tilt.LARGEST_BUFFER) {
            throw new IllegalArgumentException();
        }
    }

    // Until there are size samples or period is over, whichever there is. Null when the listener it's for is gone, or
    // when it has been closed.
    private Data[] measure(int size, long period, boolean timed, boolean uncertain, boolean valid, DataListener to) {
        int most = size > 0 ? size : Tilt.LARGEST_BUFFER;
        if (period > 0 && period / Tilt.EVERY + 1 < most) {
            most = (int) (period / Tilt.EVERY) + 1;
        }
        int[][] values = new int[3][most];
        long[] times = timed ? new long[most] : null;
        int[] now = new int[3];
        long end = System.currentTimeMillis() + period;
        int count = 0;
        while (count < most) {
            try {
                Thread.sleep(Tilt.EVERY);
            } catch (InterruptedException e) {
            }
            synchronized (this) {
                if (closed || to != listener) {
                    return null;
                }
            }
            Phone.tilt(now);
            for (int i = 0; i < 3; i++) {
                values[i][count] = now[i];
            }
            if (timed) {
                times[count] = System.currentTimeMillis();
            }
            count++;
            if (period > 0 && System.currentTimeMillis() >= end) {
                break;
            }
        }
        Data[] data = new Data[3];
        long[] when = times;
        if (timed && count < most) {
            when = new long[count];
            System.arraycopy(times, 0, when, 0, count);
        }
        for (int i = 0; i < 3; i++) {
            int[] all = values[i];
            if (count < most) {
                all = new int[count];
                System.arraycopy(values[i], 0, all, 0, count);
            }
            data[i] = new TiltData(sensor.channels[i], all, when, uncertain, valid);
        }
        return data;
    }

    public Data[] getData(int bufferSize) throws IOException {
        if (bufferSize < 1) {
            throw new IllegalArgumentException();
        }
        return getData(bufferSize, 0, false, false, false);
    }

    public Data[] getData(int bufferSize, long bufferingPeriod, boolean timestamps, boolean uncertainty, boolean validity) throws IOException {
        check(bufferSize, bufferingPeriod);
        synchronized (this) {
            if (closed) {
                throw new IOException();
            }
            if (listener != null) {
                throw new IllegalStateException();
            }
        }
        Data[] data = measure(bufferSize, bufferingPeriod, timestamps, uncertainty, validity, null);
        if (data == null) {
            throw new IOException();
        }
        return data;
    }

    public void setDataListener(DataListener listener, int bufferSize) {
        if (listener != null && bufferSize < 1) {
            throw new IllegalArgumentException();
        }
        setDataListener(listener, bufferSize, 0, false, false, false);
    }

    public synchronized void setDataListener(DataListener listener, int bufferSize, long bufferingPeriod, boolean timestamps, boolean uncertainty, boolean validity) {
        if (listener == null) {
            throw new NullPointerException();
        }
        check(bufferSize, bufferingPeriod);
        if (closed) {
            throw new IllegalStateException();
        }
        this.listener = listener;
        size = bufferSize;
        period = bufferingPeriod;
        timed = timestamps;
        uncertain = uncertainty;
        valid = validity;
        if (teller == null) {
            teller = new Thread(this);
            teller.start();
        }
    }

    public synchronized void removeDataListener() {
        if (closed) {
            throw new IllegalStateException();
        }
        listener = null;
    }

    public void run() {
        for (;;) {
            DataListener to;
            int size;
            long period;
            boolean timed, uncertain, valid;
            synchronized (this) {
                to = listener;
                if (to == null) {
                    teller = null;
                    return;
                }
                size = this.size;
                period = this.period;
                timed = this.timed;
                uncertain = this.uncertain;
                valid = this.valid;
            }
            Data[] data = measure(size, period, timed, uncertain, valid, to);
            if (data != null) {
                try {
                    to.dataReceived(this, data, false);
                } catch (Throwable problem) {
                    problem.printStackTrace();
                }
            }
        }
    }

    public void close() {
        synchronized (this) {
            if (closed) {
                return;
            }
            closed = true;
            listener = null;
        }
        count(-1);
    }
}
