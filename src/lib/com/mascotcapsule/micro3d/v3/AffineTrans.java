/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.mascotcapsule.micro3d.v3;

// Three rows of four: a turn and size with 4096 for 1, and a place
public class AffineTrans {
    public int m00;
    public int m01;
    public int m02;
    public int m03;
    public int m10;
    public int m11;
    public int m12;
    public int m13;
    public int m20;
    public int m21;
    public int m22;
    public int m23;

    public AffineTrans() {
    }

    public AffineTrans(int m00, int m01, int m02, int m03, int m10, int m11, int m12, int m13, int m20, int m21, int m22, int m23) {
        set(m00, m01, m02, m03, m10, m11, m12, m13, m20, m21, m22, m23);
    }

    public AffineTrans(AffineTrans a) {
        set(a);
    }

    public AffineTrans(int[][] a) {
        set(a);
    }

    public AffineTrans(int[] a) {
        set(a, 0);
    }

    public AffineTrans(int[] a, int offset) {
        set(a, offset);
    }

    public final void setIdentity() {
        set(4096, 0, 0, 0, 0, 4096, 0, 0, 0, 0, 4096, 0);
    }

    public final void get(int[] a) {
        get(a, 0);
    }

    public final void get(int[] a, int offset) {
        room(a, offset);
        a[offset] = m00;
        a[offset + 1] = m01;
        a[offset + 2] = m02;
        a[offset + 3] = m03;
        a[offset + 4] = m10;
        a[offset + 5] = m11;
        a[offset + 6] = m12;
        a[offset + 7] = m13;
        a[offset + 8] = m20;
        a[offset + 9] = m21;
        a[offset + 10] = m22;
        a[offset + 11] = m23;
    }

    private static void room(int[] a, int offset) {
        if (offset < 0 || a.length - offset < 12) {
            throw new IllegalArgumentException();
        }
    }

    public final void set(int[] a, int offset) {
        room(a, offset);
        m00 = a[offset];
        m01 = a[offset + 1];
        m02 = a[offset + 2];
        m03 = a[offset + 3];
        m10 = a[offset + 4];
        m11 = a[offset + 5];
        m12 = a[offset + 6];
        m13 = a[offset + 7];
        m20 = a[offset + 8];
        m21 = a[offset + 9];
        m22 = a[offset + 10];
        m23 = a[offset + 11];
    }

    public final void set(int[] a) {
        set(a, 0);
    }

    public final void set(int[][] a) {
        if (a.length < 3 || a[0].length < 4 || a[1].length < 4 || a[2].length < 4) {
            throw new IllegalArgumentException();
        }
        set(a[0][0], a[0][1], a[0][2], a[0][3], a[1][0], a[1][1], a[1][2], a[1][3], a[2][0], a[2][1], a[2][2], a[2][3]);
    }

    public final void set(int m00, int m01, int m02, int m03, int m10, int m11, int m12, int m13, int m20, int m21, int m22, int m23) {
        this.m00 = m00;
        this.m01 = m01;
        this.m02 = m02;
        this.m03 = m03;
        this.m10 = m10;
        this.m11 = m11;
        this.m12 = m12;
        this.m13 = m13;
        this.m20 = m20;
        this.m21 = m21;
        this.m22 = m22;
        this.m23 = m23;
    }

    public final void set(AffineTrans a) {
        set(a.m00, a.m01, a.m02, a.m03, a.m10, a.m11, a.m12, a.m13, a.m20, a.m21, a.m22, a.m23);
    }

    public final Vector3D transPoint(Vector3D v) {
        return transform(v);
    }

    public final Vector3D transform(Vector3D v) {
        return new Vector3D((m00 * v.x + m01 * v.y + m02 * v.z >> 12) + m03, (m10 * v.x + m11 * v.y + m12 * v.z >> 12) + m13, (m20 * v.x + m21 * v.y + m22 * v.z >> 12) + m23);
    }

    public final void rotationX(int r) {
        int s = Util3D.sin(r);
        int c = Util3D.cos(r);
        m00 = 4096;
        m01 = 0;
        m02 = 0;
        m10 = 0;
        m11 = c;
        m12 = -s;
        m20 = 0;
        m21 = s;
        m22 = c;
    }

    public final void setRotationX(int r) {
        rotationX(r);
    }

    public final void rotationY(int r) {
        int s = Util3D.sin(r);
        int c = Util3D.cos(r);
        m00 = c;
        m01 = 0;
        m02 = s;
        m10 = 0;
        m11 = 4096;
        m12 = 0;
        m20 = -s;
        m21 = 0;
        m22 = c;
    }

    public final void setRotationY(int r) {
        rotationY(r);
    }

    public final void rotationZ(int r) {
        int s = Util3D.sin(r);
        int c = Util3D.cos(r);
        m00 = c;
        m01 = -s;
        m02 = 0;
        m10 = s;
        m11 = c;
        m12 = 0;
        m20 = 0;
        m21 = 0;
        m22 = 4096;
    }

    public final void setRotationZ(int r) {
        rotationZ(r);
    }

    public final void multiply(AffineTrans a) {
        mul(this, a);
    }

    public final void mul(AffineTrans a) {
        mul(this, a);
    }

    public final void multiply(AffineTrans a, AffineTrans b) {
        mul(a, b);
    }

    public final void mul(AffineTrans a, AffineTrans b) {
        int n00 = (a.m00 * b.m00 + a.m01 * b.m10 + a.m02 * b.m20 >> 12);
        int n01 = (a.m00 * b.m01 + a.m01 * b.m11 + a.m02 * b.m21 >> 12);
        int n02 = (a.m00 * b.m02 + a.m01 * b.m12 + a.m02 * b.m22 >> 12);
        int n03 = (a.m00 * b.m03 + a.m01 * b.m13 + a.m02 * b.m23 >> 12) + a.m03;
        int n10 = (a.m10 * b.m00 + a.m11 * b.m10 + a.m12 * b.m20 >> 12);
        int n11 = (a.m10 * b.m01 + a.m11 * b.m11 + a.m12 * b.m21 >> 12);
        int n12 = (a.m10 * b.m02 + a.m11 * b.m12 + a.m12 * b.m22 >> 12);
        int n13 = (a.m10 * b.m03 + a.m11 * b.m13 + a.m12 * b.m23 >> 12) + a.m13;
        int n20 = (a.m20 * b.m00 + a.m21 * b.m10 + a.m22 * b.m20 >> 12);
        int n21 = (a.m20 * b.m01 + a.m21 * b.m11 + a.m22 * b.m21 >> 12);
        int n22 = (a.m20 * b.m02 + a.m21 * b.m12 + a.m22 * b.m22 >> 12);
        int n23 = (a.m20 * b.m03 + a.m21 * b.m13 + a.m22 * b.m23 >> 12) + a.m23;
        set(n00, n01, n02, n03, n10, n11, n12, n13, n20, n21, n22, n23);
    }

    public final void rotationV(Vector3D v, int r) {
        setRotation(v, r);
    }

    public final void setRotation(Vector3D v, int r) {
        double length = Math.sqrt((double) v.x * v.x + (double) v.y * v.y + (double) v.z * v.z);
        double x = length > 0 ? v.x / length : 0;
        double y = length > 0 ? v.y / length : 0;
        double z = length > 0 ? v.z / length : 0;
        double angle = (r & 4095) * (Math.PI / 2048);
        double s = Math.sin(angle);
        double c = Math.cos(angle);
        double d = 1 - c;
        m00 = Util3D.rounded(4096 * (x * x * d + c));
        m01 = Util3D.rounded(4096 * (x * y * d - z * s));
        m02 = Util3D.rounded(4096 * (x * z * d + y * s));
        m10 = Util3D.rounded(4096 * (x * y * d + z * s));
        m11 = Util3D.rounded(4096 * (y * y * d + c));
        m12 = Util3D.rounded(4096 * (y * z * d - x * s));
        m20 = Util3D.rounded(4096 * (x * z * d - y * s));
        m21 = Util3D.rounded(4096 * (y * z * d + x * s));
        m22 = Util3D.rounded(4096 * (z * z * d + c));
    }

    public final void setViewTrans(Vector3D pos, Vector3D look, Vector3D up) {
        lookAt(pos, look, up);
    }

    // The way it looks is +z. With x to the right and right-handed, y is down, away from up.
    public final void lookAt(Vector3D pos, Vector3D look, Vector3D up) {
        double[] z = unit(look.x, look.y, look.z);
        double[] x = unit(z[1] * up.z - z[2] * up.y, z[2] * up.x - z[0] * up.z, z[0] * up.y - z[1] * up.x);
        double[] y = { z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0] };
        m00 = Util3D.rounded(x[0] * 4096);
        m01 = Util3D.rounded(x[1] * 4096);
        m02 = Util3D.rounded(x[2] * 4096);
        m10 = Util3D.rounded(y[0] * 4096);
        m11 = Util3D.rounded(y[1] * 4096);
        m12 = Util3D.rounded(y[2] * 4096);
        m20 = Util3D.rounded(z[0] * 4096);
        m21 = Util3D.rounded(z[1] * 4096);
        m22 = Util3D.rounded(z[2] * 4096);
        m03 = -Util3D.rounded(x[0] * pos.x + x[1] * pos.y + x[2] * pos.z);
        m13 = -Util3D.rounded(y[0] * pos.x + y[1] * pos.y + y[2] * pos.z);
        m23 = -Util3D.rounded(z[0] * pos.x + z[1] * pos.y + z[2] * pos.z);
    }

    private static double[] unit(double x, double y, double z) {
        double length = Math.sqrt(x * x + y * y + z * z);
        length = length > 0 ? 1 / length : 0;
        return new double[] { x * length, y * length, z * length };
    }

    // As 16 fractions
    final void to(float[] m) {
        m[0] = m00 / 4096f;
        m[1] = m01 / 4096f;
        m[2] = m02 / 4096f;
        m[3] = m03;
        m[4] = m10 / 4096f;
        m[5] = m11 / 4096f;
        m[6] = m12 / 4096f;
        m[7] = m13;
        m[8] = m20 / 4096f;
        m[9] = m21 / 4096f;
        m[10] = m22 / 4096f;
        m[11] = m23;
        m[12] = m[13] = m[14] = 0;
        m[15] = 1;
    }
}
