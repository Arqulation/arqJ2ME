/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui.game;

import java.util.Vector;
import javax.microedition.lcdui.Graphics;

public class LayerManager {
    private final Vector layers = new Vector();
    private int viewX;
    private int viewY;
    private int viewWidth = Integer.MAX_VALUE;
    private int viewHeight = Integer.MAX_VALUE;

    public LayerManager() {
    }

    public void append(Layer layer) {
        if (layer == null) {
            throw new NullPointerException();
        }
        layers.removeElement(layer);
        layers.addElement(layer);
    }

    public void insert(Layer layer, int at) {
        if (layer == null) {
            throw new NullPointerException();
        }
        int was = layers.indexOf(layer);
        if (at < 0 || at > layers.size() - (was < 0 ? 0 : 1)) {
            throw new IndexOutOfBoundsException();
        }
        layers.removeElement(layer);
        layers.insertElementAt(layer, at);
    }

    public Layer getLayerAt(int at) {
        if (at < 0 || at >= layers.size()) {
            throw new IndexOutOfBoundsException();
        }
        return (Layer) layers.elementAt(at);
    }

    public int getSize() {
        return layers.size();
    }

    public void remove(Layer layer) {
        if (layer == null) {
            throw new NullPointerException();
        }
        layers.removeElement(layer);
    }

    public void setViewWindow(int x, int y, int width, int height) {
        if (width < 0 || height < 0) {
            throw new IllegalArgumentException();
        }
        viewX = x;
        viewY = y;
        viewWidth = width;
        viewHeight = height;
    }

    public void paint(Graphics g, int x, int y) {
        int cx = g.getClipX();
        int cy = g.getClipY();
        int cw = g.getClipWidth();
        int ch = g.getClipHeight();
        g.clipRect(x, y, viewWidth, viewHeight);
        g.translate(x - viewX, y - viewY);
        for (int i = layers.size() - 1; i >= 0; i--) {
            Layer layer = (Layer) layers.elementAt(i);
            if (layer.visible) {
                layer.paint(g);
            }
        }
        g.translate(viewX - x, viewY - y);
        g.setClip(cx, cy, cw, ch);
    }
}
