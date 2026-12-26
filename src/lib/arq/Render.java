/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

// The 3D work in C (src/phone/render.c). What a call needs is in three arrays, by the numbers below: the arrays it
// reads and writes, whole numbers, and fractions. Matrices are 16 floats, a row after another.
public final class Render {
    // Arrays
    public static final int PIXELS = 0;
    public static final int DEPTH = 1;
    public static final int INDICES = 2;
    public static final int LENGTHS = 3;
    public static final int POSITIONS = 4;     // these to TEXTURE + 1 as short[], or as float[] when they've been worked out
    public static final int NORMALS = 5;
    public static final int COLORS = 6;
    public static final int COORDS = 7;        // one for each texture
    public static final int IMAGE = 9;         // two for each texture: its bytes and its palette
    public static final int OBJECTS = 13;

    // Whole numbers
    public static final int STRIDE = 0;
    public static final int CLIP = 1;          // x0, y0, x1, y1
    public static final int VIEW = 5;          // x, y, width, height
    public static final int VERTICES = 9;
    public static final int COLOR_PARTS = 10;  // 3 or 4 in each of COLORS
    public static final int COLOR = 11;        // for all when there's no COLORS, or what to clear to
    public static final int CULL = 12;         // 1: the back, 2: the front
    public static final int CLOCKWISE = 13;
    public static final int FLAT = 14;
    public static final int TWO_SIDED = 15;
    public static final int LOCAL = 16;
    public static final int LIT = 17;
    public static final int TRACKING = 18;
    public static final int LIGHTS = 19;
    public static final int BLEND = 20;        // CompositingMode's
    public static final int WRITE = 21;        // 1: test the depth, 2: write it, 4: colors, 8: alpha
    public static final int FOG = 22;          // Fog's mode, or 0
    public static final int FOG_COLOR = 23;
    public static final int OPAQUE = 24;       // the target has no alpha
    public static final int CROP = 25;         // x, y, width, height
    public static final int TEXTURE = 29;      // for each: format (0 for none), width, height, wrap S, wrap T, filter, blending, color, parts
    public static final int TEXTURE_SIZE = 9;
    public static final int INTS = 47;

    // Fractions
    public static final int MODELVIEW = 0;
    public static final int PROJECTION = 16;
    public static final int RANGE = 32;        // near, far
    public static final int SCALE = 34;        // the positions', then what's added to x, y and z
    public static final int COORD_SCALE = 38;  // for each texture the same, then its matrix
    public static final int COORD_SIZE = 20;
    public static final int AMBIENT = 78;
    public static final int DIFFUSE = 81;      // 4
    public static final int EMISSIVE = 85;
    public static final int SPECULAR = 88;
    public static final int SHININESS = 91;
    public static final int FOG_RANGE = 92;    // near, far, density
    public static final int THRESHOLD = 95;
    public static final int OFFSET = 96;       // factor, units
    public static final int ALPHA = 98;
    public static final int PLACE = 78;        // a picture's: x, y, width, height, depth, distance
    public static final int LIGHT = 100;       // for each: mode, place 3, direction 3, color 3, attenuation 3, cosine, exponent
    public static final int LIGHT_SIZE = 16;
    public static final int MOST_LIGHTS = 8;
    public static final int FLOATS = LIGHT + LIGHT_SIZE * MOST_LIGHTS;

    // How Mascot Capsule's shapes are placed and lit
    public static final int SHADE_MATRIX = 0;  // 3 rows of 4
    public static final int SHADE_LIGHT = 12;  // direction 3, how bright, how bright all over, toon or not, its threshold, high and low
    public static final int SHADE_DOT = 21;    // how much a dot is across and down (at a distance of 1, with a perspective)
    public static final int SHADE_NEAR = 23;   // 0 without a perspective
    public static final int SHADES = 24;

    public static final int BLEND_TAKEN = 69;  // for BLEND: taken away from what's there

    private Render() {
    }

    // Triangle strips
    public static native void draw(Object[] objects, int[] ints, float[] floats);

    // A picture facing the viewer: a sprite or a background
    public static native void image(Object[] objects, int[] ints, float[] floats);

    public static native void clear(Object[] objects, int[] ints);

    // out = a times b; out may be either
    public static native void multiply(float[] out, float[] a, float[] b);

    // false when it has no inverse
    public static native boolean invert(float[] out, float[] m);

    // T R S M, from translation, scale and quaternion, in that order in parts; m may be null
    public static native void compose(float[] out, float[] parts, float[] m);

    // Vectors of 4
    public static native void transform(float[] m, float[] vectors);

    public static native double atan2(double y, double x);

    // Between the quaternions at a and b in v
    public static native void slerp(float[] out, float[] v, int a, int b, float s);

    // The same with those before and after, and how their tangents are scaled
    public static native void squad(float[] out, float[] v, int before, int a, int b, int after, float s, float scaleA, float scaleB);

    // The first n numbers of out: weight * (scale * from + bias), added to what's there or in its place. The bias is by turns of parts.
    public static native void mix(float[] out, Object from, int n, int parts, float scale, float[] bias, float weight, boolean add);

    // Vertices moved by a bone, added to out, normals and weights; then those of all bones evened out
    public static native void bone(float[] out, float[] outNormals, float[] weights, float[] positions, float[] normals, float[] m, int first, int count,
        float weight);

    public static native void bones(float[] out, float[] outNormals, float[] weights, float[] positions, float[] normals);

    // The first triangle a ray (from 3, direction 3) meets before hit[0]: hit is how far, then the shares of the second and third corners;
    // corners has which they are. cull is of sides as CULL has it.
    public static native boolean pick(int[] indices, int[] lengths, float[] positions, int cull, boolean clockwise, float[] ray, float[] hit, int[] corners);

    // Corners to the camera's side, with their colors and where they are on a picture of what's around: any of those may be null, and
    // so may own (colors of theirs) and which (the vertex each is)
    public static native void shade(float[] out, float[] colors, float[] sphere, float[] positions, float[] normals, float[] own, int[] which, int count,
        float[] shade);

    // A Mascot Capsule command's shapes as strips of 3 or 4, and how many corners they have. Points, lines and sprites, which face the
    // camera, are on its side already.
    public static native int shapes(float[] positions, float[] normals, float[] coords, float[] colors, int[] indices, int[] lengths, int command, int count,
        int[] fromPositions, int p, int[] fromNormals, int n, int[] fromCoords, int t, int[] fromColors, int c, float[] shade);

    // Between an Image2D's bytes and 0xAARRGGBB
    public static native void unpack(int[] out, byte[] from, int format);

    public static native void pack(byte[] out, int[] from, int format);

    // zlib's; null when it isn't size bytes
    public static native byte[] inflate(byte[] data, int from, int count, int size);
}
