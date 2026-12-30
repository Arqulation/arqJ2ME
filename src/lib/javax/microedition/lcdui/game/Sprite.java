/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui.game;

import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;

public class Sprite extends Layer {
    public static final int TRANS_NONE = 0;
    public static final int TRANS_MIRROR_ROT180 = 1;
    public static final int TRANS_MIRROR = 2;
    public static final int TRANS_ROT180 = 3;
    public static final int TRANS_MIRROR_ROT270 = 4;
    public static final int TRANS_ROT90 = 5;
    public static final int TRANS_ROT270 = 6;
    public static final int TRANS_MIRROR_ROT90 = 7;

    private Image image;
    private int frameWidth;       // unturned
    private int frameHeight;
    private int frames;
    private int across;
    private int[] sequence;
    private boolean ownSequence;
    private int at;               // in the sequence
    private int turn;
    private int refX;
    private int refY;
    private int hitX;             // what can be hit, on the unturned frame
    private int hitY;
    private int hitWidth;
    private int hitHeight;

    public Sprite(Image image) {
        this(image, image.getWidth(), image.getHeight());
    }

    public Sprite(Image image, int frameWidth, int frameHeight) {
        super(frameWidth, frameHeight);
        use(image, frameWidth, frameHeight);
        whole();
        defaultSequence();
    }

    public Sprite(Sprite s) {
        super(s.width, s.height);
        x = s.x;
        y = s.y;
        visible = s.visible;
        image = s.image;
        frameWidth = s.frameWidth;
        frameHeight = s.frameHeight;
        frames = s.frames;
        across = s.across;
        sequence = new int[s.sequence.length];
        System.arraycopy(s.sequence, 0, sequence, 0, sequence.length);
        ownSequence = s.ownSequence;
        at = s.at;
        turn = s.turn;
        refX = s.refX;
        refY = s.refY;
        hitX = s.hitX;
        hitY = s.hitY;
        hitWidth = s.hitWidth;
        hitHeight = s.hitHeight;
    }

    private void use(Image image, int w, int h) {
        if (w < 1 || h < 1 || image.getWidth() % w != 0 || image.getHeight() % h != 0) {
            throw new IllegalArgumentException();
        }
        this.image = image;
        frameWidth = w;
        frameHeight = h;
        across = image.getWidth() / w;
        frames = across * (image.getHeight() / h);
    }

    private void whole() {
        hitX = 0;
        hitY = 0;
        hitWidth = frameWidth;
        hitHeight = frameHeight;
    }

    private void defaultSequence() {
        sequence = new int[frames];
        for (int i = 0; i < frames; i++) {
            sequence[i] = i;
        }
        ownSequence = false;
        at = 0;
    }

    public void setImage(Image image, int w, int h) {
        int oldFrames = frames;
        boolean resized = w != frameWidth || h != frameHeight;
        int px = getRefPixelX();
        int py = getRefPixelY();
        use(image, w, h);
        if (frames < oldFrames) {
            defaultSequence();
        } else if (!ownSequence) {
            int was = at;
            defaultSequence();
            at = was;
        }
        if (resized) {
            whole();
            turnTo(turn);
            setRefPixelPosition(px, py);
        }
    }

    // --- Frames

    public void setFrame(int n) {
        if (n < 0 || n >= sequence.length) {
            throw new IndexOutOfBoundsException();
        }
        at = n;
    }

    public final int getFrame() {
        return at;
    }

    public int getRawFrameCount() {
        return frames;
    }

    public int getFrameSequenceLength() {
        return sequence.length;
    }

    public void nextFrame() {
        at = (at + 1) % sequence.length;
    }

    public void prevFrame() {
        at = (at + sequence.length - 1) % sequence.length;
    }

    public void setFrameSequence(int[] order) {
        if (order == null) {
            defaultSequence();
            return;
        }
        if (order.length < 1) {
            throw new IllegalArgumentException();
        }
        for (int i = 0; i < order.length; i++) {
            if (order[i] < 0 || order[i] >= frames) {
                throw new ArrayIndexOutOfBoundsException();
            }
        }
        sequence = new int[order.length];
        System.arraycopy(order, 0, sequence, 0, order.length);
        ownSequence = true;
        at = 0;
    }

    // --- Turning, about the reference dot

    // Where a w by h part of the frame at px, py has its corner on the turned one
    private int turnedX(int px, int py, int w, int h) {
        switch (turn) {
            case TRANS_MIRROR:
            case TRANS_ROT180: return frameWidth - px - w;
            case TRANS_MIRROR_ROT270:
            case TRANS_ROT270: return py;
            case TRANS_ROT90:
            case TRANS_MIRROR_ROT90: return frameHeight - py - h;
            default: return px;
        }
    }

    private int turnedY(int px, int py, int w, int h) {
        switch (turn) {
            case TRANS_MIRROR_ROT180:
            case TRANS_ROT180: return frameHeight - py - h;
            case TRANS_MIRROR_ROT270:
            case TRANS_ROT90: return px;
            case TRANS_ROT270:
            case TRANS_MIRROR_ROT90: return frameWidth - px - w;
            default: return py;
        }
    }

    private void turnTo(int turn) {
        this.turn = turn;
        width = (turn & 4) != 0 ? frameHeight : frameWidth;
        height = (turn & 4) != 0 ? frameWidth : frameHeight;
    }

    public void setTransform(int turn) {
        if (turn < 0 || turn > 7) {
            throw new IllegalArgumentException();
        }
        int px = getRefPixelX();
        int py = getRefPixelY();
        turnTo(turn);
        setRefPixelPosition(px, py);
    }

    public void defineReferencePixel(int px, int py) {
        refX = px;
        refY = py;
    }

    public void setRefPixelPosition(int px, int py) {
        x = px - turnedX(refX, refY, 1, 1);
        y = py - turnedY(refX, refY, 1, 1);
    }

    public int getRefPixelX() {
        return x + turnedX(refX, refY, 1, 1);
    }

    public int getRefPixelY() {
        return y + turnedY(refX, refY, 1, 1);
    }

    public final void paint(Graphics g) {
        if (g == null) {
            throw new NullPointerException();
        }
        if (visible) {
            int frame = sequence[at];
            g.drawRegion(image, frame % across * frameWidth, frame / across * frameHeight, frameWidth, frameHeight, turn, x, y, 0);
        }
    }

    // --- Hits

    public void defineCollisionRectangle(int px, int py, int w, int h) {
        if (w < 0 || h < 0) {
            throw new IllegalArgumentException();
        }
        hitX = px;
        hitY = py;
        hitWidth = w;
        hitHeight = h;
    }

    // (What Siemens' own copy of this class called it)
    public void setCollisionRectangle(int px, int py, int w, int h) {
        defineCollisionRectangle(px, py, w, h);
    }

    private int hitLeft() {
        return x + turnedX(hitX, hitY, hitWidth, hitHeight);
    }

    private int hitTop() {
        return y + turnedY(hitX, hitY, hitWidth, hitHeight);
    }

    private int hitWide() {
        return (turn & 4) != 0 ? hitHeight : hitWidth;
    }

    private int hitHigh() {
        return (turn & 4) != 0 ? hitWidth : hitHeight;
    }

    // Whether the dot there, on what it's painted on, isn't see-through
    private boolean opaque(int px, int py) {
        px -= x;
        py -= y;
        if (px < 0 || py < 0 || px >= width || py >= height) {
            return false;
        }
        int u = (turn & 4) != 0 ? py : px;
        int v = (turn & 4) != 0 ? px : py;
        if (turn == TRANS_MIRROR || turn == TRANS_ROT180 || turn == TRANS_ROT270 || turn == TRANS_MIRROR_ROT90) {
            u = frameWidth - 1 - u;
        }
        if (turn == TRANS_MIRROR_ROT180 || turn == TRANS_ROT180 || turn == TRANS_ROT90 || turn == TRANS_MIRROR_ROT90) {
            v = frameHeight - 1 - v;
        }
        int frame = sequence[at];
        return Image.pixelsOf(image)[(frame / across * frameHeight + v) * image.getWidth() + frame % across * frameWidth + u] >>> 24 != 0;
    }

    // With a box; and, by dots, what's in it: a sprite, a layer of tiles or a picture
    private boolean hits(int bx, int by, int bw, int bh, boolean dots, Sprite s, TiledLayer t, Image i) {
        int left = hitLeft();
        int top = hitTop();
        int right = left + hitWide();
        int bottom = top + hitHigh();
        left = bx > left ? bx : left;
        top = by > top ? by : top;
        right = bx + bw < right ? bx + bw : right;
        bottom = by + bh < bottom ? by + bh : bottom;
        if (left >= right || top >= bottom) {
            return false;
        }
        if (!dots && t == null) {
            return true;
        }
        for (int py = top; py < bottom; py++) {
            for (int px = left; px < right; px++) {
                if (!dots) {
                    if (t.tileAt((px - t.x) / t.getCellWidth(), (py - t.y) / t.getCellHeight()) != 0) {
                        return true;
                    }
                } else if (opaque(px, py) && (s != null ? s.opaque(px, py) : t != null ? t.opaque(px - t.x, py - t.y)
                        : Image.pixelsOf(i)[(py - by) * bw + px - bx] >>> 24 != 0)) {
                    return true;
                }
            }
        }
        return false;
    }

    public final boolean collidesWith(Sprite s, boolean pixelLevel) {
        return s.visible && visible && hits(s.hitLeft(), s.hitTop(), s.hitWide(), s.hitHigh(), pixelLevel, s, null, null);
    }

    public final boolean collidesWith(TiledLayer t, boolean pixelLevel) {
        return t.visible && visible && hits(t.x, t.y, t.width, t.height, pixelLevel, null, t, null);
    }

    public final boolean collidesWith(Image i, int px, int py, boolean pixelLevel) {
        return visible && hits(px, py, i.getWidth(), i.getHeight(), pixelLevel, null, null, i);
    }
}
