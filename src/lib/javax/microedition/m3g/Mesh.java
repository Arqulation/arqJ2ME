/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class Mesh extends Node {
    final VertexBuffer vertices;
    final IndexBuffer[] submeshes;
    final Appearance[] appearances;
    float[] posedNormals;   // with pose()

    public Mesh(VertexBuffer vertices, IndexBuffer submesh, Appearance appearance) {
        this(vertices, new IndexBuffer[] { submesh }, new Appearance[] { appearance });
    }

    public Mesh(VertexBuffer vertices, IndexBuffer[] submeshes, Appearance[] appearances) {
        if (vertices == null) {
            throw new NullPointerException();
        }
        int count = submeshes.length;
        check(count > 0 && (appearances == null || appearances.length >= count));
        this.vertices = vertices;
        this.submeshes = new IndexBuffer[count];
        this.appearances = new Appearance[count];
        for (int i = 0; i < count; i++) {
            if (submeshes[i] == null) {
                throw new NullPointerException();
            }
            this.submeshes[i] = submeshes[i];
            if (appearances != null) {
                this.appearances[i] = appearances[i];
            }
        }
    }

    Object3D fresh() {
        return new Mesh(vertices, submeshes, appearances);
    }

    int references(Object3D[] to, int at) {
        at = add(to, super.references(to, at), vertices);
        for (int i = 0; i < submeshes.length; i++) {
            at = add(to, add(to, at, submeshes[i]), appearances[i]);
        }
        return at;
    }

    // Where its vertices are now, null for where the buffer has them
    float[] pose(boolean normals) {
        return null;
    }

    private void in(int index) {
        if (index < 0 || index >= submeshes.length) {
            throw new IndexOutOfBoundsException();
        }
    }

    public void setAppearance(int index, Appearance appearance) {
        in(index);
        appearances[index] = appearance;
    }

    public Appearance getAppearance(int index) {
        in(index);
        return appearances[index];
    }

    public IndexBuffer getIndexBuffer(int index) {
        in(index);
        return submeshes[index];
    }

    public VertexBuffer getVertexBuffer() {
        return vertices;
    }

    public int getSubmeshCount() {
        return submeshes.length;
    }
}
