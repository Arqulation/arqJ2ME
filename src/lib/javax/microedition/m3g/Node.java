/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

import arq.Render;

public abstract class Node extends Transformable {
    public static final int NONE = 144;
    public static final int ORIGIN = 145;
    public static final int X_AXIS = 146;
    public static final int Y_AXIS = 147;
    public static final int Z_AXIS = 148;

    Node parent;
    Node twin;         // its copy, while the nodes under one are copied
    boolean rendering = true;
    boolean picking = true;
    float alpha = 1;
    int scope = -1;
    private int zTarget = NONE;
    private int yTarget = NONE;
    private Node zRef;
    private Node yRef;

    Node() {
    }

    Object3D copy() {
        Node n = (Node) super.copy();
        n.rendering = rendering;
        n.picking = picking;
        n.alpha = alpha;
        n.scope = scope;
        n.zTarget = zTarget;
        n.yTarget = yTarget;
        n.zRef = zRef;
        n.yRef = yRef;
        twin = n;
        return n;
    }

    static Node twinOf(Node n) {
        return n != null && n.twin != null ? n.twin : n;
    }

    // The nodes under it
    int nodes() {
        return 0;
    }

    Node node(int i) {
        return null;
    }

    // Once all are copied: what the copies have of the nodes that were
    void twinned() {
        twin.zRef = twinOf(zRef);
        twin.yRef = twinOf(yRef);
        for (int i = nodes() - 1; i >= 0; i--) {
            node(i).twinned();
        }
    }

    void untwin() {
        twin = null;
        for (int i = nodes() - 1; i >= 0; i--) {
            node(i).untwin();
        }
    }

    boolean animates(int property) {
        return property == AnimationTrack.ALPHA || property == AnimationTrack.PICKABILITY || property == AnimationTrack.VISIBILITY || super.animates(property);
    }

    void animated(int property, float[] v) {
        if (property == AnimationTrack.ALPHA) {
            alpha = clamp(v[0], 0, 1);
        } else if (property == AnimationTrack.PICKABILITY) {
            picking = v[0] >= 0.5f;
        } else if (property == AnimationTrack.VISIBILITY) {
            rendering = v[0] >= 0.5f;
        } else {
            super.animated(property, v);
        }
    }

    public void setRenderingEnable(boolean on) {
        rendering = on;
    }

    public void setPickingEnable(boolean on) {
        picking = on;
    }

    public void setScope(int scope) {
        this.scope = scope;
    }

    public void setAlphaFactor(float alpha) {
        check(alpha >= 0 && alpha <= 1);
        this.alpha = alpha;
    }

    public boolean isRenderingEnabled() {
        return rendering;
    }

    public boolean isPickingEnabled() {
        return picking;
    }

    public int getScope() {
        return scope;
    }

    public float getAlphaFactor() {
        return alpha;
    }

    public Node getParent() {
        return parent;
    }

    Node root() {
        Node n = this;
        while (n.parent != null) {
            n = n.parent;
        }
        return n;
    }

    // Its coordinates to those of a node above it, or to its root's for null
    void toAbove(Node above, float[] m) {
        Transform.identity(m);
        float[] step = new float[16];
        for (Node n = this; n != above && n != null; n = n.parent) {
            if (n.parent == null && above == null) {
                break;
            }
            n.composite(step);
            Render.multiply(m, step, m);
        }
    }

    public boolean getTransformTo(Node target, Transform t) {
        if (target == null || t == null) {
            throw new NullPointerException();
        }
        int depth = 0;
        int targetDepth = 0;
        Node a = this;
        Node b = target;
        for (Node n = this; n.parent != null; n = n.parent) {
            depth++;
        }
        for (Node n = target; n.parent != null; n = n.parent) {
            targetDepth++;
        }
        for (; depth > targetDepth; depth--) {
            a = a.parent;
        }
        for (; targetDepth > depth; targetDepth--) {
            b = b.parent;
        }
        while (a != b) {
            a = a.parent;
            b = b.parent;
        }
        if (a == null) {
            return false;
        }
        float[] up = new float[16];
        toAbove(a, up);
        if (target != a) {
            float[] down = new float[16];
            target.toAbove(a, down);
            if (!Render.invert(down, down)) {
                throw new ArithmeticException();
            }
            Render.multiply(up, down, up);
        }
        t.set(up);
        return true;
    }

    public final void align(Node reference) {
        if (reference != null && reference.root() != root()) {
            throw new IllegalArgumentException();
        }
        alignAll(reference == null ? this : reference);
    }

    private void alignAll(Node reference) {
        alignThis(reference);
        for (int i = 0, n = nodes(); i < n; i++) {
            node(i).alignAll(reference);
        }
    }

    // Where a target is, from here with the parent's axes
    private float[] toward(int target, Node reference) {
        Transform t = new Transform();
        if (reference == this || !reference.getTransformTo(parent, t)) {
            throw new IllegalStateException();
        }
        float[] v = { target == X_AXIS ? 1 : 0, target == Y_AXIS ? 1 : 0, target == Z_AXIS ? 1 : 0, target == ORIGIN ? 1 : 0 };
        t.transform(v);
        if (target == ORIGIN) {
            for (int i = 0; i < 3; i++) {
                v[i] = v[i] / v[3] - parts[i];
            }
        }
        float size = (float) Math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (size == 0) {
            return null;
        }
        v[0] /= size;
        v[1] /= size;
        v[2] /= size;
        return v;
    }

    private void alignThis(Node reference) {
        if (zTarget == NONE && yTarget == NONE) {
            return;
        }
        if (parent == null) {
            throw new IllegalStateException();
        }
        float[] z = zTarget == NONE ? null : toward(zTarget, zRef == null ? reference : zRef);
        float[] y = yTarget == NONE ? null : toward(yTarget, yRef == null ? reference : yRef);
        turned(0, 0, 0, 1);
        if (z != null) {
            // The shortest turn from (0, 0, 1); a half turn is about X
            if (z[2] < -0.999999f) {
                turned(1, 0, 0, 0);
            } else {
                turned(-z[1], z[0], 0, 1 + z[2]);
            }
        }
        if (y == null) {
            return;
        }
        if (zTarget == NONE) {
            if (y[1] < -0.999999f) {
                turned(1, 0, 0, 0);
            } else {
                turned(y[2], 0, -y[0], 1 + y[1]);
            }
            return;
        }
        // What's left to turn about the new Z: y as seen from there, flat on X and Y
        float[] m = new float[16];
        Render.compose(m, new float[] { 0, 0, 0, 1, 1, 1, parts[6], parts[7], parts[8], parts[9] }, null);
        float across = m[0] * y[0] + m[4] * y[1] + m[8] * y[2];
        float up = m[1] * y[0] + m[5] * y[1] + m[9] * y[2];
        float size = (float) Math.sqrt(across * across + up * up);
        if (size > 1e-6f) {
            across /= size;
            up /= size;
            float[] about = up < -0.999999f ? new float[] { 0, 0, 1, 0 } : new float[] { 0, 0, -across, 1 + up };
            turned(parts, 6, about, 0);
        }
    }

    public void setAlignment(Node zRef, int zTarget, Node yRef, int yTarget) {
        check(zTarget >= NONE && zTarget <= Z_AXIS && yTarget >= NONE && yTarget <= Z_AXIS && zRef != this && yRef != this);
        check(zRef != yRef || zTarget != yTarget || zTarget == NONE);
        this.zRef = zRef;
        this.yRef = yRef;
        this.zTarget = zTarget;
        this.yTarget = yTarget;
    }

    public int getAlignmentTarget(int axis) {
        check(axis == Z_AXIS || axis == Y_AXIS);
        return axis == Z_AXIS ? zTarget : yTarget;
    }

    public Node getAlignmentReference(int axis) {
        check(axis == Z_AXIS || axis == Y_AXIS);
        return axis == Z_AXIS ? zRef : yRef;
    }
}
