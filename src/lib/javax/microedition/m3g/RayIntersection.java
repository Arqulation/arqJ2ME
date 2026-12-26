/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class RayIntersection {
    Node node;
    int submesh;
    float distance;
    final float[] ray = { 0, 0, 0, 0, 0, 1 };
    final float[] coords = new float[Appearance.UNITS * 2];
    final float[] normal = { 0, 0, 1 };

    public RayIntersection() {
    }

    public Node getIntersected() {
        return node;
    }

    public void getRay(float[] to) {
        Object3D.check(to.length >= 6);
        System.arraycopy(ray, 0, to, 0, 6);
    }

    public float getDistance() {
        return distance;
    }

    public int getSubmeshIndex() {
        return submesh;
    }

    private float coord(int index, int part) {
        if (index < 0 || index >= Appearance.UNITS) {
            throw new IndexOutOfBoundsException();
        }
        return coords[index * 2 + part];
    }

    public float getTextureS(int index) {
        return coord(index, 0);
    }

    public float getTextureT(int index) {
        return coord(index, 1);
    }

    public float getNormalX() {
        return normal[0];
    }

    public float getNormalY() {
        return normal[1];
    }

    public float getNormalZ() {
        return normal[2];
    }
}
