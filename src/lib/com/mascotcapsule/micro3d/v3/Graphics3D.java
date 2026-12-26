/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.mascotcapsule.micro3d.v3;

import arq.Render;
import javax.microedition.lcdui.Graphics;
import javax.microedition.m3g.Image2D;
import javax.microedition.m3g.CompositingMode;
import javax.microedition.m3g.Texture2D;

public class Graphics3D {
    public static final int COMMAND_LIST_VERSION_1_0 = 0xFE000001;
    public static final int COMMAND_END = 0x80000000;
    public static final int COMMAND_NOP = 0x81000000;
    public static final int COMMAND_FLUSH = 0x82000000;
    public static final int COMMAND_ATTRIBUTE = 0x83000000;
    public static final int COMMAND_CLIP = 0x84000000;
    public static final int COMMAND_CENTER = 0x85000000;
    public static final int COMMAND_TEXTURE_INDEX = 0x86000000;
    public static final int COMMAND_AFFINE_INDEX = 0x87000000;
    public static final int COMMAND_PARALLEL_SCALE = 0x90000000;
    public static final int COMMAND_PARALLEL_SIZE = 0x91000000;
    public static final int COMMAND_PERSPECTIVE_FOV = 0x92000000;
    public static final int COMMAND_PERSPECTIVE_WH = 0x93000000;
    public static final int COMMAND_AMBIENT_LIGHT = 0xA0000000;
    public static final int COMMAND_DIRECTION_LIGHT = 0xA1000000;
    public static final int COMMAND_THRESHOLD = 0xAF000000;
    public static final int PRIMITVE_POINTS = 0x01000000;
    public static final int PRIMITVE_LINES = 0x02000000;
    public static final int PRIMITVE_TRIANGLES = 0x03000000;
    public static final int PRIMITVE_QUADS = 0x04000000;
    public static final int PRIMITVE_POINT_SPRITES = 0x05000000;
    public static final int POINT_SPRITE_LOCAL_SIZE = 0;
    public static final int POINT_SPRITE_PIXEL_SIZE = 1;
    public static final int POINT_SPRITE_PERSPECTIVE = 0;
    public static final int POINT_SPRITE_NO_PERS = 2;
    public static final int ENV_ATTR_LIGHTING = 1;
    public static final int ENV_ATTR_SPHERE_MAP = 2;
    public static final int ENV_ATTR_TOON_SHADING = 4;
    public static final int ENV_ATTR_SEMI_TRANSPARENT = 8;
    public static final int PATTR_LIGHTING = 1;
    public static final int PATTR_SPHERE_MAP = 2;
    public static final int PATTR_COLORKEY = 0x10;
    public static final int PATTR_BLEND_NORMAL = 0;
    public static final int PATTR_BLEND_HALF = 0x20;
    public static final int PATTR_BLEND_ADD = 0x40;
    public static final int PATTR_BLEND_SUB = 0x60;
    public static final int PDATA_NORMAL_NONE = 0;
    public static final int PDATA_NORMAL_PER_FACE = 0x200;
    public static final int PDATA_NORMAL_PER_VERTEX = 0x300;
    public static final int PDATA_COLOR_NONE = 0;
    public static final int PDATA_COLOR_PER_COMMAND = 0x400;
    public static final int PDATA_COLOR_PER_FACE = 0x800;
    public static final int PDATA_TEXURE_COORD_NONE = 0;
    public static final int PDATA_POINT_SPRITE_PARAMS_PER_CMD = 0x1000;
    public static final int PDATA_POINT_SPRITE_PARAMS_PER_FACE = 0x2000;
    public static final int PDATA_POINT_SPRITE_PARAMS_PER_VERTEX = 0x3000;
    public static final int PDATA_TEXURE_COORD = 0x3000;

    private static final int MOST = 255 * 4;       // corners one command can have

    private Graphics target;
    private Texture last;                          // a figure that was never given one gets the one used before it
    private final int[] place = new int[8];
    private static int[] depth;                    // shared, as only one's drawn on at a time
    private boolean deep;                          // something's been drawn since the depth was cleared

    private final Object[] objects = new Object[Render.OBJECTS];
    private final int[] ints = new int[Render.INTS];
    private final float[] floats = new float[Render.FLOATS];
    private final float[] shade = new float[Render.SHADES];
    private final float[] view = new float[4];
    private final float[] matrix = new float[16];

    // What a figure's or a command's corners come to
    private float[] positions = new float[MOST * 3];
    private float[] lit = new float[MOST * 3];
    private float[] sphere = new float[MOST * 2];

    // A command's shapes
    private float[] shapes;
    private float[] shapeNormals;
    private float[] shapeCoords;
    private float[] shapeColors;
    private int[] indices;
    private int[] lengths;

    public Graphics3D() {
    }

    public final void bind(Graphics graphics) {
        if (graphics == null) {
            throw new NullPointerException();
        }
        if (target != null) {
            throw new IllegalStateException();
        }
        int[] pixels = Graphics.pixelsOf(graphics);
        Graphics.place(graphics, place);
        if (depth == null || depth.length < pixels.length) {
            depth = null;
            depth = new int[pixels.length];
        }
        objects[Render.PIXELS] = pixels;
        objects[Render.DEPTH] = depth;
        ints[Render.STRIDE] = place[0];
        ints[Render.OPAQUE] = 1;
        ints[Render.VIEW + 2] = place[0];
        ints[Render.VIEW + 3] = place[1];
        clip(place[2], place[3], place[4], place[5]);
        floats[Render.RANGE + 1] = 1;
        for (int i = 0; i < 16; i += 5) {
            floats[Render.MODELVIEW + i] = 1;
            floats[Render.COORD_SCALE + 4 + i] = 1;
            floats[Render.COORD_SCALE + Render.COORD_SIZE + 4 + i] = 1;
        }
        target = graphics;
        deep = true;
        flush();
    }

    public final void release(Graphics graphics) {
        if (graphics == null) {
            throw new NullPointerException();
        }
        if (graphics != target) {
            throw new IllegalArgumentException();
        }
        target = null;
        for (int i = 0; i < objects.length; i++) {
            objects[i] = null;
        }
    }

    private void bound() {
        if (target == null) {
            throw new IllegalStateException();
        }
    }

    private void clip(int x0, int y0, int x1, int y1) {
        ints[Render.CLIP] = Math.max(x0, place[2]);
        ints[Render.CLIP + 1] = Math.max(y0, place[3]);
        ints[Render.CLIP + 2] = Math.min(x1, place[4]);
        ints[Render.CLIP + 3] = Math.min(y1, place[5]);
    }

    // What's drawn is drawn at once: only what comes after isn't behind it any more
    public final void flush() {
        bound();
        if (deep) {
            ints[Render.WRITE] = 2;
            Render.clear(objects, ints);
            deep = false;
        }
    }

    public final void dispose() {
    }

    // --- Where it's seen from, and the light

    private void look(FigureLayout layout, int x, int y) {
        int width = place[0];
        int height = place[1];
        layout.view(view, width, height);
        layout.getAffineTrans().to(matrix);
        System.arraycopy(matrix, 0, shade, Render.SHADE_MATRIX, 12);
        float left = 2f * (place[6] + x + layout.getCenterX()) / width - 1;
        float top = 1 - 2f * (place[7] + y + layout.getCenterY()) / height;
        int p = Render.PROJECTION;
        for (int i = 0; i < 16; i++) {
            floats[p + i] = 0;
        }
        floats[p] = 2 * view[0] / width;
        floats[p + 5] = -2 * view[1] / height;
        float near = view[2];
        float far = view[3];
        if (near > 0) {
            floats[p + 2] = left;
            floats[p + 6] = top;
            floats[p + 10] = (far + near) / (far - near);
            floats[p + 11] = -2 * far * near / (far - near);
            floats[p + 14] = 1;
        } else {
            floats[p + 3] = left;
            floats[p + 7] = top;
            floats[p + 10] = 1 / 32768f;
            floats[p + 15] = 1;
        }
        shade[Render.SHADE_DOT] = view[0] == 0 ? 0 : 1 / view[0];
        shade[Render.SHADE_DOT + 1] = view[1] == 0 ? 0 : 1 / view[1];
        shade[Render.SHADE_NEAR] = near;
    }

    private void light(int x, int y, int z, int parallel, int ambient, boolean toon, int threshold, int high, int low) {
        double length = Math.sqrt((double) x * x + (double) y * y + (double) z * z);
        float by = length > 0 ? (float) (1 / length) : 0;
        int s = Render.SHADE_LIGHT;
        shade[s] = x * by;
        shade[s + 1] = y * by;
        shade[s + 2] = z * by;
        shade[s + 3] = parallel / 4096f;
        shade[s + 4] = ambient / 4096f;
        shade[s + 5] = toon ? 1 : 0;
        shade[s + 6] = threshold / 255f;
        shade[s + 7] = high / 255f;
        shade[s + 8] = low / 255f;
    }

    private void light(Effect3D effect) {
        Light l = effect.getLight();
        if (l != null) {
            Vector3D d = l.getParallelLightDirection();
            light(d.x, d.y, d.z, l.getParallelLightIntensity(), l.getAmbientIntensity(), effect.getShadingType() == Effect3D.TOON_SHADING,
                effect.getToonThreshold(), effect.getToonHigh(), effect.getToonLow());
        }
    }

    // --- Drawing

    private void texture(int unit, Texture t, boolean keyed, float scale) {
        int at = Render.TEXTURE + unit * Render.TEXTURE_SIZE;
        if (t == null || t.pixels == null) {
            ints[at] = 0;
            return;
        }
        objects[Render.IMAGE + unit * 2] = t.pixels;
        objects[Render.IMAGE + unit * 2 + 1] = keyed ? t.keyed : t.palette;
        ints[at] = keyed ? Image2D.RGBA : Image2D.RGB;
        ints[at + 1] = t.width;
        ints[at + 2] = t.height;
        ints[at + 3] = 1;
        ints[at + 4] = 1;
        ints[at + 6] = unit == 0 ? Texture2D.FUNC_MODULATE : Texture2D.FUNC_ADD;
        ints[at + 8] = 2;
        floats[Render.COORD_SCALE + unit * Render.COORD_SIZE] = scale;
    }

    // blend: 0 none, 1 half, 2 added, 3 taken away
    private void draw(int[] indices, int[] lengths, int count, float[] colors, int blend, boolean both) {
        objects[Render.INDICES] = indices;
        objects[Render.LENGTHS] = lengths;
        objects[Render.POSITIONS] = positions;
        objects[Render.COLORS] = colors;
        ints[Render.VERTICES] = count;
        ints[Render.COLOR_PARTS] = 3;
        ints[Render.COLOR] = -1;
        ints[Render.CLOCKWISE] = 1;
        ints[Render.CULL] = both ? 0 : 1;
        ints[Render.BLEND] = blend == 0 ? CompositingMode.REPLACE : blend == 1 ? CompositingMode.ALPHA : blend == 2 ? CompositingMode.ALPHA_ADD : Render.BLEND_TAKEN;
        ints[Render.WRITE] = blend == 0 ? 7 : 5;
        floats[Render.ALPHA] = colors == null || blend != 1 ? 1 : 0.5f;
        ints[Render.COLOR] = blend == 1 && colors == null ? 0x80FFFFFF : -1;
        floats[Render.THRESHOLD] = 0.25f;
        Render.draw(objects, ints, floats);
        deep = true;
    }

    public final void drawFigure(Figure figure, int x, int y, FigureLayout layout, Effect3D effect) {
        renderFigure(figure, x, y, layout, effect);
        flush();
    }

    public final void renderFigure(Figure figure, int x, int y, FigureLayout layout, Effect3D effect) {
        if (figure == null || layout == null || effect == null) {
            throw new NullPointerException();
        }
        bound();
        int[] which = figure.which;
        if (which == null || figure.corners == 0) {
            return;
        }
        figure.pose();
        int n = figure.corners;
        if (positions.length < n * 3) {
            positions = new float[n * 3];
            lit = new float[n * 3];
            sphere = new float[n * 2];
        }
        look(layout, x, y);
        light(effect);
        boolean light = effect.getLight() != null;
        Texture around = effect.getSphereTexture();
        Render.shade(positions, light ? lit : null, around != null ? sphere : null, figure.positions, figure.normals, figure.colors, which, n, shade);
        objects[Render.COORDS] = figure.coords;
        objects[Render.COORDS + 1] = sphere;
        // What's see-through comes after the rest
        for (int pass = 0; pass < 2; pass++) {
            for (int i = 0; i < figure.groups; i++) {
                int flags = figure.groupFlags[i];
                int blend = effect.isTransparency() ? (flags & Figure.BLENDED) >> 1 : 0;
                if ((blend != 0) != (pass == 1) || !figure.seen(i)) {
                    continue;
                }
                Texture t = null;
                if (figure.groupTexture[i] >= 0) {
                    t = figure.texture(figure.groupTexture[i]);
                    last = t = t == null ? last : t;
                }
                texture(0, t, (flags & Figure.KEYED) != 0, t == null ? 0 : 1);
                if (t != null) {
                    size(t);
                }
                texture(1, (flags & Figure.SPHERE) != 0 ? around : null, false, 1);
                float[] colors = light && (flags & Figure.LIT) != 0 ? lit : figure.colors;
                draw(figure.groupIndices[i], figure.groupLengths[i], n, colors, blend, (flags & Figure.DOUBLE) != 0);
            }
        }
    }

    // Coordinates are in dots, which are as many parts of a texture as its sides are long
    private void size(Texture t) {
        floats[Render.COORD_SCALE + 4] = 1f / t.width;
        floats[Render.COORD_SCALE + 9] = 1f / t.height;
    }

    private void primitives(Texture texture, int command, int count, int[] vertices, int v, int[] normals, int n, int[] coords, int t, int[] colors, int c,
        boolean light, boolean transparent, Texture around) {
        if (shapes == null) {
            shapes = new float[MOST * 3];
            shapeNormals = new float[MOST * 3];
            shapeCoords = new float[MOST * 2];
            shapeColors = new float[MOST * 3];
            indices = new int[MOST];
            lengths = new int[MOST / 4];
        }
        int kind = command >>> 24;
        boolean flat = kind != 3 && kind != 4;             // it's seen from the front whichever way it is
        int corners = Render.shapes(shapes, shapeNormals, shapeCoords, shapeColors, indices, lengths, command, count, vertices, v, normals, n, coords, t, colors, c,
            shade);
        light &= (command & PATTR_LIGHTING) != 0 && (command & PDATA_NORMAL_PER_FACE) != 0 && !flat;
        last = texture != null ? texture : last;
        // (Games say they give both and mean the texture)
        boolean textured = texture != null && (kind == 5 || kind > 2 && (command & PDATA_TEXURE_COORD) == PDATA_TEXURE_COORD);
        boolean colored = !textured && (kind <= 2 || kind <= 4 && (command & 0xC00) != 0);
        if ((command & PATTR_SPHERE_MAP) == 0 || flat || (command & PDATA_NORMAL_PER_FACE) == 0) {
            around = null;
        }
        if (flat) {
            System.arraycopy(shapes, 0, positions, 0, corners * 3);
        } else {
            Render.shade(positions, light ? lit : null, around != null ? sphere : null, shapes, shapeNormals, colored ? shapeColors : null, null, corners, shade);
        }
        objects[Render.COORDS] = shapeCoords;
        objects[Render.COORDS + 1] = sphere;
        texture(0, textured ? texture : null, (command & PATTR_COLORKEY) != 0, 1);
        if (textured) {
            size(texture);
        }
        texture(1, around, false, 1);
        draw(indices, lengths, corners, light ? lit : colored ? shapeColors : null, transparent ? command >> 5 & 3 : 0, true);
    }

    public final void renderPrimitives(Texture texture, int x, int y, FigureLayout layout, Effect3D effect, int command, int numPrimitives, int[] vertexCoords,
        int[] normals, int[] textureCoords, int[] colors) {
        if (layout == null || effect == null || vertexCoords == null || normals == null || textureCoords == null || colors == null) {
            throw new NullPointerException();
        }
        int kind = command >>> 24;
        if (command < 0 || numPrimitives <= 0 || numPrimitives >= 256 || kind < 1 || kind > 5) {
            throw new IllegalArgumentException();
        }
        bound();
        look(layout, x, y);
        light(effect);
        primitives(texture, command, numPrimitives, vertexCoords, 0, normals, 0, textureCoords, 0, colors, 0, effect.getLight() != null, effect.isTransparency(),
            effect.getSphereTexture());
    }

    public final void drawCommandList(Texture texture, int x, int y, FigureLayout layout, Effect3D effect, int[] commandList) {
        drawCommandList(texture == null ? null : new Texture[] { texture }, x, y, layout, effect, commandList);
    }

    public final void drawCommandList(Texture[] textures, int x, int y, FigureLayout layout, Effect3D effect, int[] commandList) {
        if (layout == null || effect == null || commandList == null) {
            throw new NullPointerException();
        }
        bound();
        int[] list = commandList;
        if (list.length == 0 || list[0] != COMMAND_LIST_VERSION_1_0) {
            throw new IllegalArgumentException();
        }
        try {
            commands(textures, x, y, layout, effect, list);
        } catch (ArrayIndexOutOfBoundsException e) {
            throw new IllegalArgumentException();
        } finally {
            clip(place[2], place[3], place[4], place[5]);
        }
    }

    private void commands(Texture[] textures, int x, int y, FigureLayout from, Effect3D effect, int[] list) {
        FigureLayout layout = new FigureLayout();
        layout.copy(from);
        Texture texture = textures != null && textures.length > 0 ? textures[0] : null;
        Light l = effect.getLight();
        Vector3D way = l == null ? new Vector3D(0, 0, 4096) : new Vector3D(l.getParallelLightDirection());
        int parallel = l == null ? 4096 : l.getParallelLightIntensity();
        int ambient = l == null ? 0 : l.getAmbientIntensity();
        int threshold = effect.getToonThreshold();
        int high = effect.getToonHigh();
        int low = effect.getToonLow();
        int environment = (l != null ? ENV_ATTR_LIGHTING : 0) | (effect.getSphereTexture() != null ? ENV_ATTR_SPHERE_MAP : 0)
            | (effect.getShadingType() == Effect3D.TOON_SHADING ? ENV_ATTR_TOON_SHADING : 0) | (effect.isTransparency() ? ENV_ATTR_SEMI_TRANSPARENT : 0);
        boolean moved = true;
        for (int i = 1;;) {
            int command = list[i++];
            int low24 = command & 0xFFFFFF;
            switch (command & 0xFF000000) {
            case COMMAND_END:
                return;
            case COMMAND_NOP:
                i += low24;
                break;
            case COMMAND_FLUSH:
                flush();
                break;
            case COMMAND_ATTRIBUTE:
                environment = low24;
                moved = true;
                break;
            case COMMAND_CLIP:
                clip(place[6] + list[i], place[7] + list[i + 1], place[6] + list[i + 2], place[7] + list[i + 3]);
                i += 4;
                break;
            case COMMAND_CENTER:
                layout.setCenter(list[i], list[i + 1]);
                i += 2;
                moved = true;
                break;
            case COMMAND_TEXTURE_INDEX:
                if (textures == null) {
                    throw new IllegalArgumentException();
                }
                texture = textures[low24];
                break;
            case COMMAND_AFFINE_INDEX:
                layout.selectAffineTrans(low24);
                moved = true;
                break;
            case COMMAND_PARALLEL_SCALE:
                layout.setScale(list[i], list[i + 1]);
                i += 2;
                moved = true;
                break;
            case COMMAND_PARALLEL_SIZE:
                layout.setParallelSize(list[i], list[i + 1]);
                i += 2;
                moved = true;
                break;
            case COMMAND_PERSPECTIVE_FOV:
                layout.setPerspective(list[i], list[i + 1], list[i + 2]);
                i += 3;
                moved = true;
                break;
            case COMMAND_PERSPECTIVE_WH:
                layout.setPerspective(list[i], list[i + 1], list[i + 2], list[i + 3]);
                i += 4;
                moved = true;
                break;
            case COMMAND_AMBIENT_LIGHT:
                ambient = list[i++];
                moved = true;
                break;
            case COMMAND_DIRECTION_LIGHT:
                way.set(list[i], list[i + 1], list[i + 2]);
                parallel = list[i + 3];
                i += 4;
                moved = true;
                break;
            case COMMAND_THRESHOLD:
                threshold = list[i];
                high = list[i + 1];
                low = list[i + 2];
                i += 3;
                moved = true;
                break;
            default:
                int kind = command >>> 24;
                int count = command >> 16 & 255;
                if (kind < 1 || kind > 5) {
                    throw new IllegalArgumentException();
                }
                if (moved) {
                    look(layout, x, y);
                    light(way.x, way.y, way.z, parallel, ambient, (environment & ENV_ATTR_TOON_SHADING) != 0, threshold, high, low);
                    moved = false;
                }
                int sides = kind == 5 ? 1 : kind;
                int vertices = i;
                i += count * sides * 3;
                int normals = i;
                int normalKind = kind == 3 || kind == 4 ? command & 0x300 : 0;
                i += normalKind == 0x200 ? count * 3 : normalKind == 0x300 ? count * sides * 3 : 0;
                int coords = i;
                int coordKind = command & 0x3000;
                if (kind == 5) {
                    i += coordKind == 0x1000 ? 8 : coordKind == 0 ? 0 : count * 8;
                } else if (kind > 2 && coordKind == 0x3000) {
                    i += count * sides * 2;
                }
                int colors = i;
                i += (command & 0xC00) == 0x400 ? 1 : (command & 0xC00) == 0x800 ? count : 0;
                if (i > list.length) {
                    throw new IllegalArgumentException();
                }
                if (count > 0) {
                    primitives(texture, command, count, list, vertices, list, normals, list, coords, list, colors, (environment & ENV_ATTR_LIGHTING) != 0,
                        (environment & ENV_ATTR_SEMI_TRANSPARENT) != 0, (environment & ENV_ATTR_SPHERE_MAP) != 0 ? effect.getSphereTexture() : null);
                }
            }
        }
    }
}
