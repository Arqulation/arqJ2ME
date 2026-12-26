/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class Group extends Node {
    private Node[] children = new Node[4];
    private int count;

    public Group() {
    }

    Object3D fresh() {
        return new Group();
    }

    Object3D copy() {
        Group g = (Group) super.copy();
        for (int i = 0; i < count; i++) {
            g.put((Node) children[i].copy());
        }
        return g;
    }

    int nodes() {
        return count;
    }

    Node node(int i) {
        return children[i];
    }

    int references(Object3D[] to, int at) {
        at = super.references(to, at);
        for (int i = 0; i < count; i++) {
            at = add(to, at, children[i]);
        }
        return at;
    }

    private void put(Node child) {
        if (count == children.length) {
            Node[] more = new Node[count * 2];
            System.arraycopy(children, 0, more, 0, count);
            children = more;
        }
        children[count++] = child;
        child.parent = this;
    }

    public void addChild(Node child) {
        if (child == null) {
            throw new NullPointerException();
        }
        check(child != this && !(child instanceof World) && (child.parent == null || child.parent == this));
        for (Node n = parent; n != null; n = n.parent) {
            check(n != child);
        }
        if (child.parent == null) {
            put(child);
        }
    }

    public void removeChild(Node child) {
        for (int i = 0; i < count; i++) {
            if (children[i] == child && child != null) {
                System.arraycopy(children, i + 1, children, i, --count - i);
                children[count] = null;
                child.parent = null;
                return;
            }
        }
    }

    public int getChildCount() {
        return count;
    }

    public Node getChild(int index) {
        if (index < 0 || index >= count) {
            throw new IndexOutOfBoundsException();
        }
        return children[index];
    }

    public boolean pick(int scope, float ox, float oy, float oz, float dx, float dy, float dz, RayIntersection ri) {
        check(dx != 0 || dy != 0 || dz != 0);
        return pick(scope, new float[] { ox, oy, oz, dx, dy, dz }, null, ri);
    }

    public boolean pick(int scope, float x, float y, Camera camera, RayIntersection ri) {
        Transform toCamera = new Transform();
        Transform t = new Transform();
        if (!getTransformTo(camera, toCamera)) {
            throw new IllegalStateException();
        }
        if (!camera.getTransformTo(this, t)) {
            throw new IllegalStateException();
        }
        Transform back = new Transform();
        camera.getProjection(back);
        back.invert();
        float[] ends = { 2 * x - 1, 1 - 2 * y, -1, 1, 2 * x - 1, 1 - 2 * y, 1, 1 };
        back.transform(ends);
        for (int i = 0; i < 8; i++) {
            if ((i & 3) != 3) {
                ends[i] /= ends[i | 3];
            }
        }
        ends[3] = 1;
        ends[7] = 1;
        t.transform(ends);
        float[] ray = { ends[0], ends[1], ends[2], ends[4] - ends[0], ends[5] - ends[1], ends[6] - ends[2] };
        // (Sprites are looked for on the screen, from -1 to 1)
        Pick p = new Pick();
        p.camera = camera;
        p.toCamera = toCamera.m;
        p.x = 2 * x - 1;
        p.y = 1 - 2 * y;
        return pick(scope, ray, p, ri);
    }

    private boolean pick(int scope, float[] ray, Pick p, RayIntersection ri) {
        if (p == null) {
            p = new Pick();
        }
        for (Node n = this; n != null; n = n.parent) {
            if (!n.picking) {
                return false;
            }
        }
        p.scope = scope;
        p.ray = ray;
        float[] m = new float[16];
        Transform.identity(m);
        for (int i = 0; i < count; i++) {
            p.under(children[i], m);
        }
        if (p.node == null) {
            return false;
        }
        if (ri != null) {
            p.fill(ri);
        }
        return true;
    }
}
