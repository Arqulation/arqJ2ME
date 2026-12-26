/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

import arq.Render;

public class MorphingMesh extends Mesh {
    private final VertexBuffer[] targets;
    private final float[] weights;
    float[] colors;       // the targets mixed, null for the buffer's
    float[][] coords = new float[Appearance.UNITS][];

    public MorphingMesh(VertexBuffer base, VertexBuffer[] targets, IndexBuffer submesh, Appearance appearance) {
        this(base, targets, new IndexBuffer[] { submesh }, new Appearance[] { appearance });
    }

    public MorphingMesh(VertexBuffer base, VertexBuffer[] targets, IndexBuffer[] submeshes, Appearance[] appearances) {
        super(base, submeshes, appearances);
        check(targets.length > 0);
        this.targets = new VertexBuffer[targets.length];
        for (int i = 0; i < targets.length; i++) {
            if (targets[i] == null) {
                throw new NullPointerException();
            }
            this.targets[i] = targets[i];
        }
        weights = new float[targets.length];
    }

    Object3D fresh() {
        MorphingMesh m = new MorphingMesh(vertices, targets, submeshes, appearances);
        System.arraycopy(weights, 0, m.weights, 0, weights.length);
        return m;
    }

    int references(Object3D[] to, int at) {
        at = super.references(to, at);
        for (int i = 0; i < targets.length; i++) {
            at = add(to, at, targets[i]);
        }
        return at;
    }

    boolean animates(int property) {
        return property == AnimationTrack.MORPH_WEIGHTS || super.animates(property);
    }

    void animated(int property, float[] v) {
        if (property == AnimationTrack.MORPH_WEIGHTS) {
            for (int i = 0; i < weights.length; i++) {
                weights[i] = i < v.length ? v[i] : 0;
            }
        } else {
            super.animated(property, v);
        }
    }

    private static final int POSITIONS = 0;
    private static final int NORMALS = 1;
    private static final int COLORS = 2;
    private static final int COORDS = 3;

    private static VertexArray array(VertexBuffer b, int which) {
        return which == POSITIONS ? b.positions : which == NORMALS ? b.normals : which == COLORS ? b.colors : b.coords[which - COORDS];
    }

    private static void mix(float[] out, VertexBuffer b, int which, float weight, boolean add) {
        VertexArray a = array(b, which);
        float scale = which == POSITIONS ? b.positionScale : which >= COORDS ? b.coordScale[which - COORDS] : 1;
        float[] bias = which == POSITIONS ? b.positionBias : which >= COORDS ? b.coordBias[which - COORDS] : null;
        Render.mix(out, a.values, out.length, a.parts, scale, bias, weight, add);
    }

    private float[] mixed(int which) {
        VertexArray base = array(vertices, which);
        if (base == null) {
            return null;
        }
        float left = 1;
        for (int i = 0; i < weights.length; i++) {
            VertexArray a = array(targets[i], which);
            if (a == null || a.count != base.count || a.parts != base.parts) {
                throw new IllegalStateException();
            }
            left -= weights[i];
        }
        float[] out = new float[base.count * base.parts];
        mix(out, vertices, which, left, false);
        for (int i = 0; i < weights.length; i++) {
            if (weights[i] != 0) {
                mix(out, targets[i], which, weights[i], true);
            }
        }
        return out;
    }

    float[] pose(boolean all) {
        boolean still = true;
        for (int i = 0; i < weights.length; i++) {
            still &= weights[i] == 0;
        }
        posedNormals = null;
        colors = null;
        if (still) {
            for (int i = 0; i < coords.length; i++) {
                coords[i] = null;
            }
            return null;
        }
        if (all) {
            posedNormals = mixed(NORMALS);
            colors = mixed(COLORS);
            for (int i = 0; i < coords.length; i++) {
                coords[i] = mixed(COORDS + i);
            }
        }
        return mixed(POSITIONS);
    }

    public VertexBuffer getMorphTarget(int index) {
        if (index < 0 || index >= targets.length) {
            throw new IndexOutOfBoundsException();
        }
        return targets[index];
    }

    public int getMorphTargetCount() {
        return targets.length;
    }

    public void setWeights(float[] from) {
        check(from.length >= weights.length);
        System.arraycopy(from, 0, weights, 0, weights.length);
    }

    public void getWeights(float[] to) {
        check(to.length >= weights.length);
        System.arraycopy(weights, 0, to, 0, weights.length);
    }
}
