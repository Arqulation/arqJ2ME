/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.mascotcapsule.micro3d.v3;

import arq.Render;
import java.io.IOException;

// A model: corners that follow bones, and faces with a color or a texture. The layout was worked out from the files games have.
public class Figure {
    private static final int VERSION = 5;
    private static final int SHORT = 4;    // the version with only a texture's faces, and no patterns
    private static final int PLAIN = 3;    // the version whose numbers aren't packed, without normals, colors or patterns
    private static final int[] SIZES = { 8, 10, 13, 16 };

    // A face's own flags
    static final int KEYED = 1;            // color 0 is see-through
    static final int BLENDED = 6;          // half, added or taken away
    static final int DOUBLE = 16;
    static final int LIT = 32;
    static final int SPHERE = 64;

    private int vertices;
    private float[] rest;
    private float[] restNormals;
    private int[] bones;                   // for each: how many vertices, and the bone it's on
    private float[][] joints;
    private boolean posed;
    private ActionTable act;
    private int action;
    private int time;

    float[] positions;
    float[] normals;
    int corners;
    int[] which;                           // each corner's vertex
    short[] coords;
    float[] colors;                        // null when no face has one of its own
    int groups;
    int[] groupPattern;
    int[] groupTexture;                    // -1 for none
    int[] groupFlags;
    int[][] groupIndices;
    int[][] groupLengths;

    private Texture[] textures;
    private Texture texture;
    private int patterns;
    int pattern;

    public Figure(byte[] b) {
        if (b == null) {
            throw new NullPointerException();
        }
        try {
            load(b);
        } catch (ArrayIndexOutOfBoundsException e) {
            throw Bits.bad(b);
        }
    }

    public Figure(String name) throws IOException {
        this(Bits.read(name));
    }

    private void load(byte[] b) {
        Bits in = new Bits(b, 4);
        if (b[0] != 'M' || b[1] != 'B' || (b[2] != VERSION && b[2] != SHORT && b[2] != PLAIN)) {
            throw Bits.bad(b);
        }
        if (b[2] == PLAIN) {
            loadPlain(b, in);
            return;
        }
        int packed = in.take(8);
        int turned = in.take(8);
        in.half();
        vertices = in.half();
        int[] faces = { 0, 0, in.half(), in.half() };      // with a color, of 3 and 4 corners, and with a texture
        int boneCount = in.half();
        boolean whole = b[2] == VERSION;
        int textureCount = 1;
        int colorCount = 0;
        patterns = 1;
        if (whole) {
            faces[0] = in.half();
            faces[1] = in.half();
            textureCount = in.half();
            patterns = in.half();
            colorCount = in.half();
        }
        if (packed != 2 || (turned != 2 && turned != 0) || vertices > b.length || boneCount * 28 > b.length
            || (faces[0] + faces[1] + faces[2] + faces[3]) / 4 > b.length || patterns > b.length / 4 / (textureCount + 1)) {
            throw Bits.bad(b);
        }
        int[] table = new int[patterns * (textureCount + 1) * 2];
        for (int i = 0; i < table.length; i++) {
            table[i] = whole ? in.half() : faces[i];
        }

        rest = new float[vertices * 3];
        for (int i = 0; i < rest.length;) {
            int n = (in.take(6) + 1) * 3;
            int size = SIZES[in.take(2)];
            for (; n > 0; n--) {
                rest[i++] = in.signed(size);
            }
        }
        in.toByte();
        restNormals = new float[vertices * 3];
        for (int i = 0; i < rest.length && turned == 2; i += 3) {
            int x = in.signed(7);
            if (x == -64) {
                int k = in.take(3);
                if (k > 5) {
                    throw Bits.bad(b);
                }
                restNormals[i + k % 3] = k < 3 ? 1 : -1;
                continue;
            }
            int y = in.signed(7);
            float z = (float) Math.sqrt(Math.max(4096 - x * x - y * y, 0)) / 64;
            restNormals[i] = x / 64f;
            restNormals[i + 1] = y / 64f;
            restNormals[i + 2] = in.take(1) == 0 ? z : -z;
        }
        in.toByte();

        int all = faces[0] + faces[1] + faces[2] + faces[3];
        corners = (faces[0] + faces[2]) * 3 + (faces[1] + faces[3]) * 4;
        which = new int[corners];
        coords = new short[corners * 2];
        int[] group = new int[all];
        groupPattern = new int[8];
        groupTexture = new int[8];
        groupFlags = new int[8];
        int face = 0;
        int corner = 0;
        for (int kind = 0; kind < 4; kind += 2) {
            boolean colored = kind == 0;
            if (faces[kind] + faces[kind + 1] == 0) {
                continue;
            }
            int flagBits = in.take(8);
            int cornerBits = in.take(8);
            int partBits = whole ? in.take(8) : 7;
            int numberBits = whole ? in.take(8) : 0;
            if (flagBits > 24 || cornerBits > 16 || partBits > 15 || numberBits > 16) {
                throw Bits.bad(b);
            }
            float[] own = null;
            if (colored) {
                in.take(8);
                own = new float[colorCount * 3];
                for (int i = 0; i < own.length; i++) {
                    own[i] = in.take(8) / 255f;
                }
                colors = new float[corners * 3];
                for (int i = 0; i < colors.length; i++) {
                    colors[i] = 1;
                }
            }
            for (int sides = 3; sides <= 4; sides++) {
                int left = faces[kind + sides - 3];
                for (int p = 0; p < patterns; p++) {
                    for (int t = colored ? -1 : 0; t < (colored ? 0 : textureCount); t++) {
                        int n = table[(p * (textureCount + 1) + t + 1) * 2 + sides - 3];
                        for (; n > 0 && left > 0; n--, left--) {
                            int flags = in.take(flagBits) << (colored ? 1 : 0);    // (without KEYED)
                            for (int i = 0; i < sides; i++) {
                                int v = in.take(cornerBits);
                                if (v >= vertices) {
                                    throw Bits.bad(b);
                                }
                                which[corner + i] = v;
                            }
                            if (colored) {
                                int c = in.take(numberBits) * 3;
                                for (int i = 0; i < sides; i++) {
                                    System.arraycopy(own, c, colors, (corner + i) * 3, 3);
                                }
                            } else {
                                for (int i = 0; i < sides * 2; i++) {
                                    coords[corner * 2 + i] = (short) in.take(partBits);
                                }
                            }
                            corner += sides;
                            group[face++] = groupOf(p, t, flags) << 3 | sides;
                        }
                    }
                }
                if (left != 0) {
                    throw Bits.bad(b);
                }
            }
        }
        in.toByte();
        gather(group);
        loadBones(b, in, boneCount);
    }

    private void loadPlain(byte[] b, Bits in) {
        vertices = in.half();
        int three = in.half();
        int four = in.half();
        int boneCount = in.half();
        if (vertices * 6 + three * 14 + four * 18 + boneCount * 28 > b.length) {
            throw Bits.bad(b);
        }
        patterns = 1;
        rest = new float[vertices * 3];
        restNormals = new float[vertices * 3];
        for (int i = 0; i < rest.length; i++) {
            rest[i] = (short) in.half();
        }
        corners = three * 3 + four * 4;
        which = new int[corners];
        coords = new short[corners * 2];
        int[] group = new int[three + four];
        groupPattern = new int[8];
        groupTexture = new int[8];
        groupFlags = new int[8];
        for (int face = 0, corner = 0; face < group.length; face++) {
            int sides = face < three ? 3 : 4;
            int flags = in.half();
            for (int i = 0; i < sides; i++) {
                which[corner + i] = in.half();
                if (which[corner + i] >= vertices) {
                    throw Bits.bad(b);
                }
            }
            for (int i = 0; i < sides * 2; i++) {
                coords[corner * 2 + i] = (short) in.take(8);
            }
            corner += sides;
            flags = ((flags & 2) != 0 ? KEYED : 0) | ((flags & 4) != 0 ? DOUBLE : 0);
            group[face] = groupOf(0, 0, flags) << 3 | sides;
        }
        gather(group);
        loadBones(b, in, boneCount);
    }

    private void loadBones(byte[] b, Bits in, int boneCount) {
        bones = new int[boneCount * 2];
        joints = new float[boneCount][];
        int owned = 0;
        for (int i = 0; i < boneCount; i++) {
            bones[i * 2] = in.half();
            owned += bones[i * 2];
            bones[i * 2 + 1] = (short) in.half();
            float[] m = new float[16];
            for (int k = 0; k < 12; k++) {
                m[k] = (short) in.half() / ((k & 3) == 3 ? 1f : 4096f);
            }
            m[15] = 1;
            joints[i] = m;
        }
        if (owned != vertices) {
            throw Bits.bad(b);
        }
        positions = new float[vertices * 3];
        normals = new float[vertices * 3];
    }

    // Faces that are drawn alike
    private int groupOf(int pattern, int texture, int flags) {
        for (int i = groups - 1; i >= 0; i--) {
            if (groupPattern[i] == pattern && groupTexture[i] == texture && groupFlags[i] == flags) {
                return i;
            }
        }
        if (groups == groupPattern.length) {
            groupPattern = longer(groupPattern);
            groupTexture = longer(groupTexture);
            groupFlags = longer(groupFlags);
        }
        groupPattern[groups] = pattern;
        groupTexture[groups] = texture;
        groupFlags[groups] = flags;
        return groups++;
    }

    private static int[] longer(int[] a) {
        int[] more = new int[a.length * 2];
        System.arraycopy(a, 0, more, 0, a.length);
        return more;
    }

    // A face of four has its corners in a strip's order in the file
    private void gather(int[] group) {
        int[] faces = new int[groups];
        int[] sides = new int[groups];
        for (int i = 0; i < group.length; i++) {
            faces[group[i] >> 3]++;
            sides[group[i] >> 3] += group[i] & 7;
        }
        groupIndices = new int[groups][];
        groupLengths = new int[groups][];
        for (int i = 0; i < groups; i++) {
            groupLengths[i] = new int[faces[i]];
            groupIndices[i] = new int[sides[i]];
            faces[i] = sides[i] = 0;
        }
        for (int i = 0, corner = 0; i < group.length; i++) {
            int g = group[i] >> 3;
            int n = group[i] & 7;
            groupLengths[g][faces[g]++] = n;
            for (; n > 0; n--) {
                groupIndices[g][sides[g]++] = corner++;
            }
        }
    }

    public final void dispose() {
        which = null;
    }

    public final void setPosture(ActionTable act, int action, int frame) {
        if (act == null) {
            throw new NullPointerException();
        }
        act.check(action);
        int seen = act.data == null ? -1 : act.pattern(action, frame);
        pattern = seen == -1 ? pattern : seen;
        posed &= this.act == act && this.action == action && time == frame;
        this.act = act;
        this.action = action;
        time = frame;
    }

    // Puts the vertices where the bones have them
    final void pose() {
        if (posed) {
            return;
        }
        posed = true;
        float[] weights = new float[vertices];
        positions = new float[vertices * 3];
        normals = new float[vertices * 3];
        float[][] places = new float[joints.length][];
        float[] move = new float[16];
        boolean moves = act != null && act.data != null;
        for (int i = 0, first = 0; i < joints.length; i++) {
            float[] m = new float[16];
            int parent = bones[i * 2 + 1];
            System.arraycopy(joints[i], 0, m, 0, 16);
            if (parent >= 0 && parent < i) {
                Render.multiply(m, places[parent], m);
            }
            if (moves && i < act.bones) {
                act.move(action, i, time, move);
                Render.multiply(m, m, move);
            }
            places[i] = m;
            Render.bone(positions, normals, weights, rest, restNormals, m, first, bones[i * 2], 1);
            first += bones[i * 2];
        }
        Render.bones(positions, normals, weights, rest, restNormals);
    }

    public final Texture getTexture() {
        return texture;
    }

    public final void setTexture(Texture t) {
        if (!t.model) {
            throw new IllegalArgumentException();
        }
        textures = new Texture[] { t };
        texture = t;
    }

    public final void setTexture(Texture[] t) {
        for (int i = 0; i < t.length; i++) {
            if (!t[i].model) {
                throw new IllegalArgumentException();
            }
        }
        if (t.length == 0) {
            throw new IllegalArgumentException();
        }
        textures = t;
        texture = null;
    }

    // For a group of faces: its own of several, unless one was selected for all
    final Texture texture(int number) {
        return texture != null ? texture : textures != null && number < textures.length ? textures[number] : null;
    }

    public final int getNumTextures() {
        return textures == null ? 0 : textures.length;
    }

    public final void selectTexture(int idx) {
        if (textures == null || idx < 0 || idx >= textures.length) {
            throw new IllegalArgumentException();
        }
        texture = textures[idx];
    }

    public final int getNumPattern() {
        return patterns;
    }

    public final void setPattern(int idx) {
        pattern = idx;
    }

    final boolean seen(int group) {
        int p = groupPattern[group];
        return p == 0 || p <= 32 && (pattern >>> p - 1 & 1) != 0;
    }
}
