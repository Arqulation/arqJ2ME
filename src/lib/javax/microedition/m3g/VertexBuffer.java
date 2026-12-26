/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class VertexBuffer extends Object3D {
    int count;
    VertexArray positions;
    float positionScale = 1;
    float[] positionBias = new float[3];
    VertexArray normals;
    VertexArray colors;
    int color = -1;
    final VertexArray[] coords = new VertexArray[Appearance.UNITS];
    final float[] coordScale = new float[Appearance.UNITS];
    final float[][] coordBias = new float[Appearance.UNITS][3];

    public VertexBuffer() {
    }

    Object3D fresh() {
        VertexBuffer b = new VertexBuffer();
        b.count = count;
        b.setPositions(positions, positionScale, positionBias);
        b.normals = normals;
        b.colors = colors;
        b.color = color;
        for (int i = 0; i < coords.length; i++) {
            b.coords[i] = coords[i];
            b.coordScale[i] = coordScale[i];
            System.arraycopy(coordBias[i], 0, b.coordBias[i], 0, 3);
        }
        return b;
    }

    int references(Object3D[] to, int at) {
        at = add(to, add(to, add(to, super.references(to, at), positions), normals), colors);
        for (int i = 0; i < coords.length; i++) {
            at = add(to, at, coords[i]);
        }
        return at;
    }

    boolean animates(int property) {
        return property == AnimationTrack.ALPHA || property == AnimationTrack.COLOR;
    }

    void animated(int property, float[] v) {
        color = property == AnimationTrack.ALPHA ? alpha(v[0], color) : color(v, color);
    }

    // To draw or pick with
    void ready() {
        if (positions == null) {
            throw new IllegalStateException();
        }
    }

    // a in the place of one of the arrays: they're all as long
    private void fits(VertexArray a, VertexArray instead) {
        boolean other = positions != null && positions != instead || normals != null && normals != instead || colors != null && colors != instead;
        for (int i = 0; i < coords.length; i++) {
            other |= coords[i] != null && coords[i] != instead;
        }
        if (a == null) {
            count = other ? count : 0;
            return;
        }
        check(!other || a.count == count);
        count = a.count;
    }

    private static void biased(float[] to, float[] from, int parts) {
        for (int i = 0; i < 3; i++) {
            to[i] = from == null || i >= parts ? 0 : from[i];
        }
    }

    public int getVertexCount() {
        return count;
    }

    public void setPositions(VertexArray a, float scale, float[] bias) {
        if (a != null) {
            check(a.parts == 3 && (bias == null || bias.length >= 3));
        }
        fits(a, positions);
        positions = a;
        if (a != null) {
            positionScale = scale;
            biased(positionBias, bias, 3);
        }
    }

    public void setTexCoords(int index, VertexArray a, float scale, float[] bias) {
        if (index < 0 || index >= coords.length) {
            throw new IndexOutOfBoundsException();
        }
        if (a != null) {
            check(a.parts < 4 && (bias == null || bias.length >= a.parts));
        }
        fits(a, coords[index]);
        coords[index] = a;
        if (a != null) {
            coordScale[index] = scale;
            biased(coordBias[index], bias, a.parts);
        }
    }

    public void setNormals(VertexArray a) {
        check(a == null || a.parts == 3);
        fits(a, normals);
        normals = a;
    }

    public void setColors(VertexArray a) {
        check(a == null || a.parts > 2 && a.size == 1);
        fits(a, colors);
        colors = a;
    }

    private static void about(VertexArray a, float scale, float[] bias, float[] to) {
        if (a != null && to != null) {
            check(to.length >= a.parts + 1);
            to[0] = scale;
            System.arraycopy(bias, 0, to, 1, a.parts);
        }
    }

    public VertexArray getPositions(float[] scaleBias) {
        about(positions, positionScale, positionBias, scaleBias);
        return positions;
    }

    public VertexArray getTexCoords(int index, float[] scaleBias) {
        if (index < 0 || index >= coords.length) {
            throw new IndexOutOfBoundsException();
        }
        about(coords[index], coordScale[index], coordBias[index], scaleBias);
        return coords[index];
    }

    public VertexArray getNormals() {
        return normals;
    }

    public VertexArray getColors() {
        return colors;
    }

    public void setDefaultColor(int argb) {
        color = argb;
    }

    public int getDefaultColor() {
        return color;
    }
}
