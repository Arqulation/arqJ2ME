/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

import arq.Render;

// Looks for the first thing a ray meets
final class Pick {
    int scope;
    float[] ray;
    Camera camera;        // for sprites: the group's coordinates to its own, and the place on the screen
    float[] toCamera;
    float x;
    float y;

    Node node;
    private int submesh;
    private final float[] hit = { Float.MAX_VALUE, 0, 0 };
    private final int[] corners = new int[3];
    private float s;
    private float t;

    // m: from the parent's coordinates to the group's
    void under(Node n, float[] m) {
        if (!n.picking) {
            return;
        }
        float[] own = new float[16];
        n.composite(own);
        Render.multiply(own, m, own);
        if ((n.scope & scope) != 0) {
            if (n instanceof Mesh) {
                mesh((Mesh) n, own);
            } else if (n instanceof Sprite3D && camera != null) {
                sprite((Sprite3D) n, own);
            }
        }
        for (int i = 0, count = n.nodes(); i < count; i++) {
            under(n.node(i), own);
        }
    }

    private void mesh(Mesh mesh, float[] m) {
        float[] back = new float[16];
        if (!Render.invert(back, m)) {
            return;
        }
        float[] v = { ray[0], ray[1], ray[2], 1, ray[3], ray[4], ray[5], 0 };
        Render.transform(back, v);
        float[] local = { v[0], v[1], v[2], v[4], v[5], v[6] };
        VertexBuffer vertices = mesh.vertices;
        vertices.ready();
        float[] positions = mesh.pose(false);
        if (positions == null) {
            positions = vertices.positions.floats(vertices.positionScale, vertices.positionBias);
        }
        for (int i = 0; i < mesh.submeshes.length; i++) {
            Appearance a = mesh.appearances[i];
            if (a == null) {
                continue;
            }
            PolygonMode p = a.polygonMode;
            IndexBuffer b = mesh.submeshes[i];
            b.check(vertices.count);
            if (Render.pick(b.indices, b.lengths, positions, p == null ? 1 : p.cull(), p != null && p.winding == PolygonMode.WINDING_CW, local, hit, corners)) {
                node = mesh;
                submesh = i;
            }
        }
    }

    private void sprite(Sprite3D sprite, float[] m) {
        if (!sprite.scaled || sprite.appearance == null || sprite.cropWidth == 0 || sprite.cropHeight == 0) {
            return;
        }
        float[] view = new float[16];
        Render.multiply(view, toCamera, m);
        Transform projection = new Transform();
        camera.getProjection(projection);
        float[] place = new float[6];
        if (!sprite.place(view, projection.m, place) || place[2] <= 0 || place[3] <= 0) {
            return;
        }
        float across = (x - place[0]) / place[2] + 0.5f;
        float down = (place[1] - y) / place[3] + 0.5f;
        if (across < 0 || across >= 1 || down < 0 || down >= 1 || place[4] < -1 || place[4] > 1) {
            return;
        }
        // How far along the ray its depth is
        Transform back = new Transform(projection);
        back.invert();
        float[] v = { x, y, -1, 1, x, y, 1, 1, x, y, place[4], 1 };
        back.transform(v);
        float near = v[2] / v[3];
        float far = v[6] / v[7];
        float distance = (v[10] / v[11] - near) / (far - near);
        if (distance < 0 || distance >= hit[0] || !sprite.solid(across, down)) {
            return;
        }
        hit[0] = distance;
        node = sprite;
        submesh = 0;
        s = across;
        t = down;
    }

    private float share(float a, float b, float c) {
        return a + hit[1] * (b - a) + hit[2] * (c - a);
    }

    void fill(RayIntersection to) {
        to.node = node;
        to.submesh = submesh;
        to.distance = hit[0];
        System.arraycopy(ray, 0, to.ray, 0, 6);
        to.normal[0] = 0;
        to.normal[1] = 0;
        to.normal[2] = 1;
        for (int i = 0; i < 4; i++) {
            to.coords[i] = 0;
        }
        if (!(node instanceof Mesh)) {
            to.coords[0] = s;
            to.coords[1] = t;
            return;
        }
        Mesh mesh = (Mesh) node;
        VertexBuffer v = mesh.vertices;
        mesh.pose(true);
        float[] normals = mesh.posedNormals;
        if (normals != null || v.normals != null) {
            float size = 0;
            float[] n = to.normal;
            for (int i = 0; i < 3; i++) {
                n[i] = normals != null ? share(normals[corners[0] * 3 + i], normals[corners[1] * 3 + i], normals[corners[2] * 3 + i])
                    : share(v.normals.values[corners[0] * 3 + i], v.normals.values[corners[1] * 3 + i], v.normals.values[corners[2] * 3 + i]);
                size += n[i] * n[i];
            }
            size = (float) Math.sqrt(size);
            for (int i = 0; i < 3 && size > 0; i++) {
                n[i] /= size;
            }
        }
        for (int unit = 0; unit < Appearance.UNITS; unit++) {
            VertexArray c = v.coords[unit];
            if (c == null) {
                continue;
            }
            float[] st = { 0, 0, 0, 1 };
            for (int i = 0; i < c.parts; i++) {
                st[i] = share(c.values[corners[0] * c.parts + i], c.values[corners[1] * c.parts + i], c.values[corners[2] * c.parts + i]) * v.coordScale[unit]
                    + v.coordBias[unit][i];
            }
            Texture2D texture = mesh.appearances[submesh].textures[unit];
            if (texture != null) {
                float[] m = new float[16];
                texture.composite(m);
                Render.transform(m, st);
            }
            to.coords[unit * 2] = st[0] / st[3];
            to.coords[unit * 2 + 1] = st[1] / st[3];
        }
    }
}
