/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.game;

import com.siemens.mp.misc.NativeMem;
import java.util.Vector;
import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;

public class GraphicObjectManager extends NativeMem {
    private final Vector objects = new Vector();

    public GraphicObjectManager() {
    }

    public void addObject(GraphicObject o) {
        objects.addElement(o);
    }

    public void insertObject(GraphicObject o, int position) {
        objects.insertElementAt(o, position);
    }

    public int getObjectPosition(GraphicObject o) {
        return objects.indexOf(o);
    }

    public GraphicObject getObjectAt(int index) {
        return (GraphicObject) objects.elementAt(index);
    }

    public void deleteObject(GraphicObject o) {
        objects.removeElement(o);
    }

    public void deleteObject(int position) {
        objects.removeElementAt(position);
    }

    public void paint(Image image, int x, int y) {
        Graphics g = image.getGraphics();
        for (int i = 0; i < objects.size(); i++) {
            GraphicObject o = (GraphicObject) objects.elementAt(i);
            if (o.getVisible()) {
                o.paint(g, x, y);
            }
        }
    }

    public void paint(ExtendedImage image, int x, int y) {
        paint(image.getImage(), x, y);
    }

    public static byte[] createTextureBits(int width, int height, byte[] texture) {
        byte[] bits = new byte[width * height + 7 >> 3];
        for (int i = 0; i < width * height; i++) {
            if (texture[i] != 0) {
                bits[i >> 3] |= 0x80 >> (i & 7);
            }
        }
        return bits;
    }
}
