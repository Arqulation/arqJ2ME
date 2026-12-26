/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.mascotcapsule.micro3d.v3;

public class Light {
    private Vector3D direction;
    private int parallel;
    private int ambient;

    public Light() {
        this(new Vector3D(0, 0, 4096), 4096, 0);
    }

    public Light(Vector3D dir, int dirIntensity, int ambIntensity) {
        setParallelLightDirection(dir);
        parallel = dirIntensity;
        ambient = ambIntensity;
    }

    public final int getDirIntensity() {
        return parallel;
    }

    public final void setDirIntensity(int p) {
        parallel = p;
    }

    public final int getParallelLightIntensity() {
        return parallel;
    }

    public final void setParallelLightIntensity(int p) {
        parallel = p;
    }

    public final int getAmbIntensity() {
        return ambient;
    }

    public final void setAmbIntensity(int p) {
        ambient = p;
    }

    public final int getAmbientIntensity() {
        return ambient;
    }

    public final void setAmbientIntensity(int p) {
        ambient = p;
    }

    public final Vector3D getDirection() {
        return direction;
    }

    public final void setDirection(Vector3D v) {
        if (v == null) {
            throw new NullPointerException();
        }
        direction = v;
    }

    public final Vector3D getParallelLightDirection() {
        return direction;
    }

    public final void setParallelLightDirection(Vector3D v) {
        if (v == null) {
            throw new NullPointerException();
        }
        direction = v;
    }
}
