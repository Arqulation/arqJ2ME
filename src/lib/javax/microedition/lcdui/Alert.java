/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Phone;
import java.util.Vector;

public class Alert extends Screen {
    public static final int FOREVER = -2;
    public static final Command DISMISS_COMMAND = new Command("OK", Command.OK, 0);

    private static final int USUAL = 3000;

    private String text;
    private Image image;
    private AlertType type;
    private int timeout = USUAL;
    private Gauge indicator;
    private long until;             // when it goes by itself, 0 for never
    private final Vector dismiss = new Vector();
    Displayable after;              // what comes after it

    public Alert(String title) {
        this(title, null, null, null);
    }

    public Alert(String title, String text, Image image, AlertType type) {
        this.text = text;
        this.image = image;
        this.type = type;
        dismiss.addElement(DISMISS_COMMAND);
        setTitle(title);
    }

    public int getDefaultTimeout() {
        return USUAL;
    }

    public int getTimeout() {
        return stays() ? FOREVER : timeout;
    }

    public void setTimeout(int ms) {
        if (ms <= 0 && ms != FOREVER) {
            throw new IllegalArgumentException();
        }
        timeout = ms;
        time();
    }

    public AlertType getType() {
        return type;
    }

    public void setType(AlertType type) {
        this.type = type;
    }

    public String getString() {
        return text;
    }

    public void setString(String text) {
        this.text = text;
        changed();
    }

    public Image getImage() {
        return image;
    }

    public void setImage(Image image) {
        this.image = image;
        changed();
    }

    public void setIndicator(Gauge gauge) {
        if (gauge != null && (gauge.owner != null || gauge.isInteractive() || !gauge.commands.isEmpty() || gauge.label != null)) {
            throw new IllegalArgumentException();
        }
        if (indicator != null) {
            indicator.setInAlert(false);
        }
        indicator = gauge;
        if (gauge != null) {
            gauge.setInAlert(true);
        }
        changed();
    }

    public Gauge getIndicator() {
        return indicator;
    }

    public void addCommand(Command c) {
        if (c != DISMISS_COMMAND) {
            super.addCommand(c);
            time();
        }
    }

    public void removeCommand(Command c) {
        if (c != DISMISS_COMMAND) {
            super.removeCommand(c);
        }
    }

    Vector present() {
        Vector all = super.present();
        return all.isEmpty() ? dismiss : all;
    }

    boolean softEmpty() {
        return false;
    }

    // Until it's dismissed
    private boolean stays() {
        return timeout == FOREVER || commands.size() > 1;
    }

    // --- Shown, until its time is up or a command

    void show(Displayable next) {
        after = next;
    }

    private void time() {
        until = Display.PHONE.isShown(this) && !stays() ? System.currentTimeMillis() + timeout : 0;
    }

    void appear() {
        scroll = 0;
        time();
        if (type != null) {
            type.playSound(Display.PHONE);
        }
    }

    void hidden() {
        super.hidden();
        until = 0;
    }

    void command(Command c) {
        if (listener != null) {
            act(c);
        } else if (after != null) {
            Display.PHONE.setCurrent(after);
        }
    }

    long idle() {
        long more = super.idle();
        if (until == 0) {
            return more;
        }
        long left = until - System.currentTimeMillis();
        if (left <= 0) {
            until = 0;
            command((Command) present().elementAt(0));
            return 1;
        }
        return more != 0 && more < left ? more : left;
    }

    void keyDown(int key, boolean repeated) {
        if (key == Phone.FIRE && !repeated && present().size() == 1) {
            command((Command) present().elementAt(0));
        } else {
            super.keyDown(key, repeated);
        }
    }

    private int lay(Graphics g, int width) {
        int y = 4;
        if (image != null) {
            if (g != null) {
                g.drawImage(image, width / 2, y, Graphics.TOP | Graphics.HCENTER);
            }
            y += image.height + 4;
        }
        if (text != null) {
            if (g != null) {
                g.setColor(Look.INK);
            }
            y += Look.wrapped(g, Look.TEXT, text, Look.GAP, y, width - 2 * Look.GAP, Graphics.LEFT) + 4;
        }
        if (indicator != null) {
            int high = indicator.contentHeight(width);
            if (g != null) {
                g.translate(Look.GAP, y);
                indicator.paintItem(g, width - 2 * Look.GAP, high, false);
                g.translate(-Look.GAP, -y);
            }
            y += high + 4;
        }
        return y;
    }

    int contentHeight() {
        return lay(null, wide() - 4);
    }

    void paintScreen(Graphics g, int width) {
        lay(g, width);
    }
}
