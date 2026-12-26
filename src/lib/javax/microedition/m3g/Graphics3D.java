/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

import arq.Render;
import java.util.Hashtable;
import javax.microedition.lcdui.Graphics;

public final class Graphics3D {
    public static final int ANTIALIAS = 2;
    public static final int DITHER = 4;
    public static final int TRUE_COLOR = 8;
    public static final int OVERWRITE = 16;

    private static final int BIGGEST = 1024;
    private static final Graphics3D instance = new Graphics3D();

    private Object target;
    private Image2D image;                // when that's the target
    private int hints;
    private boolean deep;
    private int[] depth;                  // kept for the next target
    private final int[] place = new int[8];   // the target's, as Graphics.place has it
    private int viewX;
    private int viewY;
    private int viewWidth;
    private int viewHeight;
    private float near;
    private float far = 1;

    private Camera camera;
    private final Transform cameraPlace = new Transform();
    private Light[] lights = new Light[8];
    private Transform[] lightPlaces = new Transform[8];
    private int lightCount;

    private final Object[] objects = new Object[Render.OBJECTS];
    private final int[] ints = new int[Render.INTS];
    private final float[] floats = new float[Render.FLOATS];
    private final float[] toCamera = new float[16];
    private final Transform projection = new Transform();

    // What's to be drawn, in the order it's found: a submesh or a sprite, from its own coordinates to the camera's
    private Node[] nodes = new Node[32];
    private int[] submeshes = new int[32];
    private float[][] places = new float[32][];
    private float[] alphas = new float[32];
    private float[][] poses = new float[32][];
    private int count;

    private Graphics3D() {
    }

    public static Graphics3D getInstance() {
        return instance;
    }

    public static Hashtable getProperties() {
        Hashtable h = new Hashtable();
        Boolean no = new Boolean(false);
        Boolean yes = new Boolean(true);
        h.put("supportAntialiasing", no);
        h.put("supportTrueColor", no);
        h.put("supportDithering", no);
        h.put("supportMipmapping", no);
        h.put("supportPerspectiveCorrection", yes);
        h.put("supportLocalCameraLighting", yes);
        h.put("maxLights", new Integer(Render.MOST_LIGHTS));
        h.put("maxViewportWidth", new Integer(BIGGEST));
        h.put("maxViewportHeight", new Integer(BIGGEST));
        h.put("maxViewportDimension", new Integer(BIGGEST));
        h.put("maxTextureDimension", new Integer(Texture2D.BIGGEST));
        h.put("maxSpriteCropDimension", new Integer(Sprite3D.MOST_CROP));
        h.put("maxTransformsPerVertex", new Integer(8));
        h.put("numTextureUnits", new Integer(Appearance.UNITS));
        return h;
    }

    // --- The target

    public void bindTarget(Object target) {
        bindTarget(target, true, 0);
    }

    public void bindTarget(Object target, boolean depthBuffer, int hints) {
        if (target == null) {
            throw new NullPointerException();
        }
        if (this.target != null) {
            throw new IllegalStateException();
        }
        Object3D.check((hints & ~(ANTIALIAS | DITHER | TRUE_COLOR | OVERWRITE)) == 0);
        int[] pixels;
        Image2D image = null;
        if (target instanceof Graphics) {
            Graphics g = (Graphics) target;
            pixels = Graphics.pixelsOf(g);
            Graphics.place(g, place);
        } else {
            Object3D.check(target instanceof Image2D);
            image = (Image2D) target;
            Object3D.check(image.isMutable() && image.format >= Image2D.RGB && image.width <= BIGGEST && image.height <= BIGGEST);
            pixels = new int[image.width * image.height];
            Render.unpack(pixels, image.pixels, image.format);
            for (int i = 0; i < 8; i++) {
                place[i] = 0;
            }
            place[0] = image.width;
            place[1] = image.height;
            place[4] = image.width;
            place[5] = image.height;
        }
        if (depthBuffer && (depth == null || depth.length < pixels.length)) {
            depth = null;
            depth = new int[pixels.length];
        }
        this.target = target;
        this.image = image;
        this.hints = hints;
        deep = depthBuffer;
        objects[Render.PIXELS] = pixels;
        objects[Render.DEPTH] = depthBuffer ? depth : null;
        ints[Render.STRIDE] = place[0];
        ints[Render.OPAQUE] = image == null || image.format == Image2D.RGB ? 1 : 0;
        viewX = place[2] - place[6];
        viewY = place[3] - place[7];
        viewWidth = Math.max(place[4] - place[2], 1);
        viewHeight = Math.max(place[5] - place[3], 1);
        view();
    }

    public void releaseTarget() {
        if (target == null) {
            return;
        }
        if (image != null) {
            Render.pack(image.pixels, (int[]) objects[Render.PIXELS], image.format);
        }
        target = null;
        image = null;
        for (int i = 0; i < objects.length; i++) {
            objects[i] = null;
        }
    }

    public Object getTarget() {
        return target;
    }

    public int getHints() {
        return hints;
    }

    public boolean isDepthBufferEnabled() {
        return deep;
    }

    private void bound() {
        if (target == null) {
            throw new IllegalStateException();
        }
    }

    // The part of the viewport that's inside the clip
    private void view() {
        int x = viewX + place[6];
        int y = viewY + place[7];
        ints[Render.VIEW] = x;
        ints[Render.VIEW + 1] = y;
        ints[Render.VIEW + 2] = viewWidth;
        ints[Render.VIEW + 3] = viewHeight;
        ints[Render.CLIP] = Math.max(x, place[2]);
        ints[Render.CLIP + 1] = Math.max(y, place[3]);
        ints[Render.CLIP + 2] = Math.min(x + viewWidth, place[4]);
        ints[Render.CLIP + 3] = Math.min(y + viewHeight, place[5]);
    }

    public void setViewport(int x, int y, int width, int height) {
        Object3D.check(width > 0 && height > 0 && width <= BIGGEST && height <= BIGGEST);
        viewX = x;
        viewY = y;
        viewWidth = width;
        viewHeight = height;
        view();
    }

    public int getViewportX() {
        return viewX;
    }

    public int getViewportY() {
        return viewY;
    }

    public int getViewportWidth() {
        return viewWidth;
    }

    public int getViewportHeight() {
        return viewHeight;
    }

    public void setDepthRange(float near, float far) {
        Object3D.check(near >= 0 && near <= 1 && far >= 0 && far <= 1);
        this.near = near;
        this.far = far;
    }

    public float getDepthRangeNear() {
        return near;
    }

    public float getDepthRangeFar() {
        return far;
    }

    public void clear(Background b) {
        bound();
        if (b != null && b.image != null) {
            Object3D.check(b.image.format == (ints[Render.OPAQUE] != 0 ? Image2D.RGB : Image2D.RGBA));
        }
        ints[Render.WRITE] = (b == null || b.colorClear ? 4 : 0) | (b == null || b.depthClear ? 2 : 0);
        ints[Render.COLOR] = b == null ? 0 : b.color;
        Render.clear(objects, ints);
        if (b == null || !b.colorClear || b.image == null || b.cropWidth == 0 || b.cropHeight == 0) {
            return;
        }
        ints[Render.WRITE] = 12;
        ints[Render.BLEND] = CompositingMode.REPLACE;
        ints[Render.FOG] = 0;
        floats[Render.THRESHOLD] = 0;
        floats[Render.ALPHA] = 1;
        picture(b.image, b.cropX, b.cropY, b.cropWidth, b.cropHeight, b.modeX == Background.REPEAT, b.modeY == Background.REPEAT);
        floats[Render.PLACE] = ints[Render.VIEW];
        floats[Render.PLACE + 1] = ints[Render.VIEW + 1];
        floats[Render.PLACE + 2] = viewWidth;
        floats[Render.PLACE + 3] = viewHeight;
        floats[Render.PLACE + 4] = 0;
        floats[Render.PLACE + 5] = 0;
        Render.image(objects, ints, floats);
    }

    private void picture(Image2D image, int x, int y, int width, int height, boolean repeatX, boolean repeatY) {
        objects[Render.IMAGE] = image.pixels;
        objects[Render.IMAGE + 1] = image.palette;
        int at = Render.TEXTURE;
        ints[at] = image.format;
        ints[at + 1] = image.width;
        ints[at + 2] = image.height;
        ints[at + 3] = repeatX ? 1 : 0;
        ints[at + 4] = repeatY ? 1 : 0;
        ints[Render.CROP] = x;
        ints[Render.CROP + 1] = y;
        ints[Render.CROP + 2] = width;
        ints[Render.CROP + 3] = height;
    }

    // --- The camera and the lights

    public void setCamera(Camera camera, Transform t) {
        Transform place = new Transform();
        if (t != null) {
            place.set(t);
        }
        if (camera != null) {
            Transform back = new Transform(place);
            back.invert();
        }
        this.camera = camera;
        cameraPlace.set(place);
    }

    public Camera getCamera(Transform t) {
        if (t != null) {
            t.set(cameraPlace);
        }
        return camera;
    }

    public int addLight(Light light, Transform t) {
        if (light == null) {
            throw new NullPointerException();
        }
        if (lightCount == lights.length) {
            Light[] more = new Light[lightCount * 2];
            Transform[] morePlaces = new Transform[lightCount * 2];
            System.arraycopy(lights, 0, more, 0, lightCount);
            System.arraycopy(lightPlaces, 0, morePlaces, 0, lightCount);
            lights = more;
            lightPlaces = morePlaces;
        }
        lights[lightCount] = light;
        lightPlaces[lightCount] = t == null ? new Transform() : new Transform(t);
        return lightCount++;
    }

    public void setLight(int index, Light light, Transform t) {
        if (index < 0 || index >= lightCount) {
            throw new IndexOutOfBoundsException();
        }
        lights[index] = light;
        lightPlaces[index] = t == null ? new Transform() : new Transform(t);
    }

    public void resetLights() {
        for (int i = 0; i < lightCount; i++) {
            lights[i] = null;
            lightPlaces[i] = null;
        }
        lightCount = 0;
    }

    public int getLightCount() {
        return lightCount;
    }

    public Light getLight(int index, Transform t) {
        if (index < 0 || index >= lightCount) {
            throw new IndexOutOfBoundsException();
        }
        if (t != null) {
            t.set(lightPlaces[index]);
        }
        return lights[index];
    }

    // --- Drawing

    // The camera's side of it all; false when there's nothing it could see
    private boolean look() {
        bound();
        if (camera == null) {
            throw new IllegalStateException();
        }
        if (!Render.invert(toCamera, cameraPlace.m)) {
            throw new ArithmeticException();
        }
        if (!camera.deep()) {
            return false;
        }
        camera.getProjection(projection);
        System.arraycopy(projection.m, 0, floats, Render.PROJECTION, 16);
        floats[Render.RANGE] = near;
        floats[Render.RANGE + 1] = far;
        count = 0;
        return true;
    }

    public void render(World world) {
        if (world == null) {
            throw new NullPointerException();
        }
        bound();
        Camera c = world.camera;
        Transform t = new Transform();
        if (c == null || !c.getTransformTo(world, t)) {
            throw new IllegalStateException();
        }
        if (world.background != null && world.background.image != null
            && world.background.image.format != (ints[Render.OPAQUE] != 0 ? Image2D.RGB : Image2D.RGBA)) {
            throw new IllegalStateException();
        }
        setCamera(c, t);
        clear(world.background);
        resetLights();
        float[] m = new float[16];
        Transform.identity(m);
        if (world.rendering) {
            for (int i = 0, n = world.nodes(); i < n; i++) {
                light(world.node(i), m);
            }
        }
        if (look() && world.rendering) {
            for (int i = 0, n = world.nodes(); i < n; i++) {
                find(world.node(i), toCamera, world.alpha, false);
            }
            drawAll();
        }
    }

    public void render(Node node, Transform t) {
        if (node == null) {
            throw new NullPointerException();
        }
        Object3D.check(node instanceof Sprite3D || node instanceof Mesh || node instanceof Group);
        if (look()) {
            float[] m = toCamera;
            if (t != null) {
                m = new float[16];
                Render.multiply(m, toCamera, t.m);
            }
            find(node, m, 1, true);
            drawAll();
        }
    }

    public void render(VertexBuffer vertices, IndexBuffer triangles, Appearance appearance, Transform t) {
        render(vertices, triangles, appearance, t, -1);
    }

    public void render(VertexBuffer vertices, IndexBuffer triangles, Appearance appearance, Transform t, int scope) {
        if (vertices == null || triangles == null || appearance == null) {
            throw new NullPointerException();
        }
        if (look() && (scope & camera.scope) != 0) {
            float[] m = toCamera;
            if (t != null) {
                m = new float[16];
                Render.multiply(m, toCamera, t.m);
            }
            draw(vertices, null, null, triangles, appearance, m, 1, scope);
        }
    }

    // The lights of a world that are on
    private void light(Node n, float[] m) {
        if (!n.rendering) {
            return;
        }
        int under = n.nodes();
        if (under == 0 && !(n instanceof Light)) {
            return;
        }
        float[] own = new float[16];
        n.composite(own);
        Render.multiply(own, m, own);
        if (n instanceof Light) {
            Transform t = new Transform();
            t.set(own);
            addLight((Light) n, t);
        }
        for (int i = 0; i < under; i++) {
            light(n.node(i), own);
        }
    }

    // What there is to draw at a node and under it. m is from the parent's coordinates, or the node's own when it's top.
    private void find(Node n, float[] m, float alpha, boolean top) {
        if (!n.rendering) {
            return;
        }
        alpha *= n.alpha;
        int under = n.nodes();
        boolean seen = (n.scope & camera.scope) != 0 && (n instanceof Mesh || n instanceof Sprite3D);
        if (!seen && under == 0) {
            return;
        }
        float[] own = m;
        if (!top && !n.plain()) {
            own = new float[16];
            n.composite(own);
            Render.multiply(own, m, own);
        }
        if (seen && n instanceof Mesh) {
            Mesh mesh = (Mesh) n;
            float[] pose = null;
            boolean posed = false;
            for (int i = 0; i < mesh.submeshes.length; i++) {
                if (mesh.appearances[i] != null) {
                    if (!posed) {
                        mesh.vertices.ready();
                        pose = mesh.pose(true);
                        posed = true;
                    }
                    add(n, i, own, alpha, pose);
                }
            }
        } else if (seen && ((Sprite3D) n).appearance != null) {
            add(n, 0, own, alpha, null);
        }
        for (int i = 0; i < under; i++) {
            find(n.node(i), own, alpha, false);
        }
    }

    private void add(Node n, int submesh, float[] m, float alpha, float[] pose) {
        if (count == nodes.length) {
            Node[] moreNodes = new Node[count * 2];
            int[] moreSubmeshes = new int[count * 2];
            float[][] morePlaces = new float[count * 2][];
            float[] moreAlphas = new float[count * 2];
            float[][] morePoses = new float[count * 2][];
            System.arraycopy(nodes, 0, moreNodes, 0, count);
            System.arraycopy(submeshes, 0, moreSubmeshes, 0, count);
            System.arraycopy(places, 0, morePlaces, 0, count);
            System.arraycopy(alphas, 0, moreAlphas, 0, count);
            System.arraycopy(poses, 0, morePoses, 0, count);
            nodes = moreNodes;
            submeshes = moreSubmeshes;
            places = morePlaces;
            alphas = moreAlphas;
            poses = morePoses;
        }
        nodes[count] = n;
        submeshes[count] = submesh;
        places[count] = m;
        alphas[count] = alpha;
        poses[count++] = pose;
    }

    private int order(int i) {
        Node n = nodes[i];
        return (n instanceof Mesh ? ((Mesh) n).appearances[submeshes[i]] : ((Sprite3D) n).appearance).order();
    }

    // Layer by layer, and what's seen through after the rest of its layer
    private void drawAll() {
        try {
            int now = Integer.MAX_VALUE;
            for (int i = 0; i < count; i++) {
                now = Math.min(now, order(i));
            }
            while (now != Integer.MAX_VALUE) {
                int next = Integer.MAX_VALUE;
                for (int i = 0; i < count; i++) {
                    int order = order(i);
                    if (order == now) {
                        Node n = nodes[i];
                        if (n instanceof Mesh) {
                            Mesh mesh = (Mesh) n;
                            draw(mesh.vertices, mesh, poses[i], mesh.submeshes[submeshes[i]], mesh.appearances[submeshes[i]], places[i], alphas[i], n.scope);
                        } else {
                            draw((Sprite3D) n, places[i], alphas[i]);
                        }
                    } else if (order > now) {
                        next = Math.min(next, order);
                    }
                }
                now = next;
            }
        } finally {
            for (int i = 0; i < count; i++) {
                nodes[i] = null;
                places[i] = null;
                poses[i] = null;
            }
            count = 0;
        }
    }

    private void rgb(int at, int color, float by) {
        floats[at] = (color >> 16 & 255) / 255f * by;
        floats[at + 1] = (color >> 8 & 255) / 255f * by;
        floats[at + 2] = (color & 255) / 255f * by;
    }

    private void compose(CompositingMode c, Fog fog) {
        int write = 15;
        if (c != null) {
            write = (c.depthTest ? 1 : 0) | (c.depthWrite ? 2 : 0) | (c.colorWrite ? 4 : 0) | (c.alphaWrite ? 8 : 0);
        }
        ints[Render.WRITE] = write;
        ints[Render.BLEND] = c == null ? CompositingMode.REPLACE : c.blending;
        floats[Render.THRESHOLD] = c == null ? 0 : c.threshold;
        floats[Render.OFFSET] = c == null ? 0 : c.offsetFactor;
        floats[Render.OFFSET + 1] = c == null ? 0 : c.offsetUnits;
        ints[Render.FOG] = fog == null ? 0 : fog.mode;
        if (fog != null) {
            ints[Render.FOG_COLOR] = fog.color;
            floats[Render.FOG_RANGE] = fog.near;
            floats[Render.FOG_RANGE + 1] = fog.far;
            floats[Render.FOG_RANGE + 2] = fog.density;
        }
    }

    private void draw(VertexBuffer v, Mesh mesh, float[] pose, IndexBuffer triangles, Appearance a, float[] m, float alpha, int scope) {
        v.ready();
        triangles.check(v.count);
        MorphingMesh morph = mesh instanceof MorphingMesh ? (MorphingMesh) mesh : null;
        System.arraycopy(m, 0, floats, Render.MODELVIEW, 16);
        objects[Render.INDICES] = triangles.indices;
        objects[Render.LENGTHS] = triangles.lengths;
        objects[Render.POSITIONS] = pose != null ? (Object) pose : v.positions.values;
        floats[Render.SCALE] = v.positionScale;
        System.arraycopy(v.positionBias, 0, floats, Render.SCALE + 1, 3);
        ints[Render.VERTICES] = v.count;
        objects[Render.NORMALS] = mesh != null && mesh.posedNormals != null ? (Object) mesh.posedNormals : v.normals == null ? null : v.normals.values;
        objects[Render.COLORS] = morph != null && morph.colors != null ? (Object) morph.colors : v.colors == null ? null : v.colors.values;
        ints[Render.COLOR_PARTS] = v.colors == null ? 4 : v.colors.parts;
        ints[Render.COLOR] = v.color;
        floats[Render.ALPHA] = alpha;

        PolygonMode p = a.polygonMode;
        ints[Render.CULL] = p == null ? 1 : p.cull();
        ints[Render.CLOCKWISE] = p != null && p.winding == PolygonMode.WINDING_CW ? 1 : 0;
        ints[Render.FLAT] = p != null && p.shading == PolygonMode.SHADE_FLAT ? 1 : 0;
        ints[Render.TWO_SIDED] = p != null && p.twoSided ? 1 : 0;
        ints[Render.LOCAL] = p != null && p.local ? 1 : 0;
        compose(a.compositingMode, a.fog);
        material(a.material, scope);
        for (int i = 0; i < Appearance.UNITS; i++) {
            Texture2D t = a.textures[i];
            int at = Render.TEXTURE + i * Render.TEXTURE_SIZE;
            VertexArray c = v.coords[i];
            if (t == null || c == null) {
                ints[at] = 0;
                continue;
            }
            Image2D image = t.image;
            objects[Render.IMAGE + i * 2] = image.pixels;
            objects[Render.IMAGE + i * 2 + 1] = image.palette;
            objects[Render.COORDS + i] = morph != null && morph.coords[i] != null ? (Object) morph.coords[i] : c.values;
            ints[at] = image.format;
            ints[at + 1] = image.width;
            ints[at + 2] = image.height;
            ints[at + 3] = t.wrapS == Texture2D.WRAP_REPEAT ? 1 : 0;
            ints[at + 4] = t.wrapT == Texture2D.WRAP_REPEAT ? 1 : 0;
            ints[at + 5] = t.filter == Texture2D.FILTER_LINEAR ? 1 : 0;
            ints[at + 6] = t.blending;
            ints[at + 7] = t.color;
            ints[at + 8] = c.parts;
            int to = Render.COORD_SCALE + i * Render.COORD_SIZE;
            floats[to] = v.coordScale[i];
            System.arraycopy(v.coordBias[i], 0, floats, to + 1, 3);
            t.composite(texture);
            System.arraycopy(texture, 0, floats, to + 4, 16);
        }
        Render.draw(objects, ints, floats);
    }

    private final float[] texture = new float[16];

    private void material(Material m, int scope) {
        ints[Render.LIT] = m == null ? 0 : 1;
        if (m == null) {
            return;
        }
        ints[Render.TRACKING] = m.tracking ? 1 : 0;
        rgb(Render.AMBIENT, m.ambient, 1);
        rgb(Render.DIFFUSE, m.diffuse, 1);
        floats[Render.DIFFUSE + 3] = (m.diffuse >>> 24) / 255f;
        rgb(Render.EMISSIVE, m.emissive, 1);
        rgb(Render.SPECULAR, m.specular, 1);
        floats[Render.SHININESS] = m.shininess;
        int n = 0;
        float[] place = new float[8];
        for (int i = 0; i < lightCount && n < Render.MOST_LIGHTS; i++) {
            Light l = lights[i];
            if (l == null || !l.rendering || (l.scope & scope) == 0) {
                continue;
            }
            int at = Render.LIGHT + n++ * Render.LIGHT_SIZE;
            floats[at] = l.mode;
            rgb(at + 7, l.color, l.intensity);
            if (l.mode == Light.AMBIENT) {
                continue;
            }
            // From its own coordinates, where it shines along -Z from the origin, to the camera's
            for (int j = 0; j < 8; j++) {
                place[j] = j == 3 ? 1 : j == 6 ? -1 : 0;
            }
            Render.transform(lightPlaces[i].m, place);
            Render.transform(toCamera, place);
            for (int j = 0; j < 3; j++) {
                floats[at + 1 + j] = place[j] / place[3];
                floats[at + 4 + j] = place[4 + j];
            }
            floats[at + 10] = l.constant;
            floats[at + 11] = l.linear;
            floats[at + 12] = l.quadratic;
            floats[at + 13] = l.angle == 90 ? 0 : (float) Math.cos(l.angle * (Math.PI / 180));
            floats[at + 14] = l.exponent;
        }
        ints[Render.LIGHTS] = n;
    }

    private void draw(Sprite3D s, float[] m, float alpha) {
        float[] at = new float[6];
        if (s.cropWidth == 0 || s.cropHeight == 0 || !s.place(m, projection.m, at) || at[4] < -1 || at[4] > 1) {
            return;
        }
        float width = s.scaled ? at[2] * viewWidth / 2 : Math.abs(s.cropWidth);
        float height = s.scaled ? at[3] * viewHeight / 2 : Math.abs(s.cropHeight);
        float x = ints[Render.VIEW] + (at[0] + 1) * viewWidth / 2 - width / 2;
        float y = ints[Render.VIEW + 1] + (1 - at[1]) * viewHeight / 2 - height / 2;
        if (!s.scaled) {
            // A dot of it is a dot of the screen
            x = (float) Math.floor(x + 0.5f);
            y = (float) Math.floor(y + 0.5f);
        }
        compose(s.appearance.compositingMode, s.appearance.fog);
        picture(s.image, s.cropX, s.cropY, s.cropWidth, s.cropHeight, false, false);
        floats[Render.ALPHA] = alpha;
        floats[Render.PLACE] = x;
        floats[Render.PLACE + 1] = y;
        floats[Render.PLACE + 2] = width;
        floats[Render.PLACE + 3] = height;
        floats[Render.PLACE + 4] = near + (far - near) * (at[4] + 1) / 2;
        floats[Render.PLACE + 5] = at[5];
        Render.image(objects, ints, floats);
    }
}
