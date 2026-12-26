/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class World extends Group {
    Background background;
    Camera camera;

    public World() {
    }

    Object3D fresh() {
        return new World();
    }

    Object3D copy() {
        World w = (World) super.copy();
        w.background = background;
        w.camera = camera;
        return w;
    }

    void twinned() {
        super.twinned();
        ((World) twin).camera = (Camera) twinOf(camera);
    }

    int references(Object3D[] to, int at) {
        return add(to, add(to, super.references(to, at), camera), background);
    }

    public void setBackground(Background background) {
        this.background = background;
    }

    public Background getBackground() {
        return background;
    }

    public void setActiveCamera(Camera camera) {
        if (camera == null) {
            throw new NullPointerException();
        }
        this.camera = camera;
    }

    public Camera getActiveCamera() {
        return camera;
    }
}
