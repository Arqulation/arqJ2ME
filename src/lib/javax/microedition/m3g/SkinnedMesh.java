/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

import arq.Render;

public class SkinnedMesh extends Mesh {
    private final Group skeleton;
    private Node[] bones = new Node[4];
    private int[] ranges = new int[12];     // for each: the first vertex, how many, and the weight
    private float[][] rest = new float[4][];
    private int count;

    public SkinnedMesh(VertexBuffer vertices, IndexBuffer submesh, Appearance appearance, Group skeleton) {
        this(vertices, new IndexBuffer[] { submesh }, new Appearance[] { appearance }, skeleton);
    }

    public SkinnedMesh(VertexBuffer vertices, IndexBuffer[] submeshes, Appearance[] appearances, Group skeleton) {
        super(vertices, submeshes, appearances);
        if (skeleton == null) {
            throw new NullPointerException();
        }
        check(skeleton.parent == null && !(skeleton instanceof World));
        this.skeleton = skeleton;
        skeleton.parent = this;
    }

    Object3D fresh() {
        SkinnedMesh m = new SkinnedMesh(vertices, submeshes, appearances, (Group) skeleton.copy());
        for (int i = 0; i < count; i++) {
            m.put(twinOf(bones[i]), rest[i], ranges[i * 3], ranges[i * 3 + 1], ranges[i * 3 + 2]);
        }
        return m;
    }

    int nodes() {
        return 1;
    }

    Node node(int i) {
        return skeleton;
    }

    int references(Object3D[] to, int at) {
        return add(to, super.references(to, at), skeleton);
    }

    private void put(Node bone, float[] atRest, int first, int vertices, int weight) {
        if (count == bones.length) {
            Node[] moreBones = new Node[count * 2];
            float[][] moreRest = new float[count * 2][];
            int[] moreRanges = new int[count * 6];
            System.arraycopy(bones, 0, moreBones, 0, count);
            System.arraycopy(rest, 0, moreRest, 0, count);
            System.arraycopy(ranges, 0, moreRanges, 0, count * 3);
            bones = moreBones;
            rest = moreRest;
            ranges = moreRanges;
        }
        bones[count] = bone;
        rest[count] = atRest;
        ranges[count * 3] = first;
        ranges[count * 3 + 1] = vertices;
        ranges[count * 3 + 2] = weight;
        count++;
    }

    private void inSkeleton(Node bone) {
        Node n = bone;
        while (n != skeleton && n != null) {
            n = n.parent;
        }
        check(n != null);
    }

    public Group getSkeleton() {
        return skeleton;
    }

    public void addTransform(Node bone, int weight, int first, int vertices) {
        if (bone == null) {
            throw new NullPointerException();
        }
        inSkeleton(bone);
        check(weight > 0 && vertices > 0);
        if (first < 0 || first + vertices > 65535) {
            throw new IndexOutOfBoundsException();
        }
        float[] m = new float[16];
        bone.toAbove(this, m);
        if (!Render.invert(m, m)) {
            throw new ArithmeticException();
        }
        put(bone, m, first, vertices, weight);
    }

    public void getBoneTransform(Node bone, Transform t) {
        if (bone == null || t == null) {
            throw new NullPointerException();
        }
        inSkeleton(bone);
        for (int i = 0; i < count; i++) {
            if (bones[i] == bone) {
                t.set(rest[i]);
                return;
            }
        }
        t.setIdentity();
    }

    public int getBoneVertices(Node bone, int[] indices, float[] weights) {
        if (bone == null) {
            throw new NullPointerException();
        }
        inSkeleton(bone);
        int most = 0;
        for (int i = 0; i < count; i++) {
            most = Math.max(most, ranges[i * 3] + ranges[i * 3 + 1]);
        }
        float[] all = new float[most];
        float[] own = new float[most];
        for (int i = 0; i < count; i++) {
            for (int v = ranges[i * 3], end = v + ranges[i * 3 + 1]; v < end; v++) {
                all[v] += ranges[i * 3 + 2];
                if (bones[i] == bone) {
                    own[v] += ranges[i * 3 + 2];
                }
            }
        }
        int found = 0;
        for (int v = 0; v < most; v++) {
            found += own[v] > 0 ? 1 : 0;
        }
        check((indices == null || indices.length >= found) && (weights == null || weights.length >= found));
        for (int v = 0, at = 0; v < most; v++) {
            if (own[v] > 0) {
                if (indices != null) {
                    indices[at] = v;
                }
                if (weights != null) {
                    weights[at] = own[v] / all[v];
                }
                at++;
            }
        }
        return found;
    }

    float[] pose(boolean normals) {
        posedNormals = null;
        if (count == 0) {
            return null;
        }
        VertexBuffer v = vertices;
        float[] from = v.positions.floats(v.positionScale, v.positionBias);
        float[] fromNormals = normals && v.normals != null ? v.normals.floats(1, null) : null;
        float[] out = new float[from.length];
        float[] weights = new float[v.count];
        posedNormals = fromNormals == null ? null : new float[fromNormals.length];
        float[] m = new float[16];
        for (int i = 0; i < count; i++) {
            int first = ranges[i * 3];
            int vertices = ranges[i * 3 + 1];
            if (first + vertices > v.count) {
                throw new IllegalStateException();
            }
            bones[i].toAbove(this, m);
            Render.multiply(m, m, rest[i]);
            Render.bone(out, posedNormals, weights, from, fromNormals, m, first, vertices, ranges[i * 3 + 2]);
        }
        Render.bones(out, posedNormals, weights, from, fromNormals);
        return out;
    }
}
