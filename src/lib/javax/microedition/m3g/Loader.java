/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

import arq.Render;
import arq.Resource;
import java.io.IOException;
import java.util.Hashtable;
import javax.microedition.lcdui.Image;

public class Loader {
    private static final byte[] MARK = { (byte) 0xAB, 'J', 'S', 'R', '1', '8', '4', (byte) 0xBB, '\r', '\n', 0x1A, '\n' };
    private static final int DEEPEST = 8;   // files that name files

    private final String name;     // null for one from an array
    private final int depth;
    private byte[] data;
    private int at;
    private int end;
    private Object3D[] objects = new Object3D[64];
    private boolean[] used = new boolean[64];
    private int count;

    // What a node, a mesh or a texture has before there's one to give it to
    private int userID;
    private AnimationTrack[] tracks;
    private Hashtable userObject;
    private float[] parts;
    private float[] matrix;

    private Loader(String name, int depth) {
        this.name = name;
        this.depth = depth;
    }

    public static Object3D[] load(String name) throws IOException {
        if (name == null) {
            throw new NullPointerException();
        }
        return load(name, 0);
    }

    public static Object3D[] load(byte[] data, int offset) throws IOException {
        if (offset < 0 || offset >= data.length) {
            throw new IndexOutOfBoundsException();
        }
        return new Loader(null, 0).file(data, offset);
    }

    private static Object3D[] load(String name, int depth) throws IOException {
        if (depth > DEEPEST) {
            throw new IOException(name);
        }
        return new Loader(name, depth).file(Resource.whole(name), 0);
    }

    private static boolean starts(byte[] data, int from, byte[] with) {
        for (int i = 0; i < with.length; i++) {
            if (from + i >= data.length || data[from + i] != with[i]) {
                return false;
            }
        }
        return true;
    }

    private Object3D[] file(byte[] file, int from) throws IOException {
        try {
            return starts(file, from, MARK) ? scene(file, from) : new Object3D[] { picture(file, from) };
        } catch (IndexOutOfBoundsException e) {
            throw new IOException(name);
        } catch (IllegalArgumentException e) {
            throw new IOException(name);
        } catch (IllegalStateException e) {
            throw new IOException(name);
        } catch (ArithmeticException e) {
            throw new IOException(name);
        } catch (ClassCastException e) {
            throw new IOException(name);
        } catch (NullPointerException e) {
            throw new IOException(name);
        } catch (NegativeArraySizeException e) {
            throw new IOException(name);
        }
    }

    private static Image2D picture(byte[] file, int from) {
        Image image = Image.createImage(file, from, file.length - from);
        int format = Image2D.RGB;
        if (file[from] == (byte) 0x89) {
            // By the PNG's own kind; a palette with see-through colors is RGBA
            int kind = file[from + 25];
            boolean clear = false;
            for (int i = from + 33; i + 8 <= file.length && file[i + 4] != 'I'; i += 12 + big(file, i)) {
                clear |= file[i + 4] == 't' && file[i + 5] == 'R' && file[i + 6] == 'N' && file[i + 7] == 'S';
                if (big(file, i) < 0) {
                    break;
                }
            }
            format = kind == 0 ? clear ? Image2D.LUMINANCE_ALPHA : Image2D.LUMINANCE : kind == 4 ? Image2D.LUMINANCE_ALPHA
                : kind == 6 || clear ? Image2D.RGBA : Image2D.RGB;
        }
        return new Image2D(format, image);
    }

    private static int big(byte[] d, int i) {
        return d[i] << 24 | (d[i + 1] & 255) << 16 | (d[i + 2] & 255) << 8 | d[i + 3] & 255;
    }

    // --- Numbers

    private int octet() {
        if (at >= end) {
            throw new IndexOutOfBoundsException();
        }
        return data[at++] & 255;
    }

    private boolean flag() {
        int v = octet();
        Object3D.check(v < 2);
        return v == 1;
    }

    private int half() {
        return octet() | octet() << 8;
    }

    private int word() {
        return half() | half() << 16;
    }

    private float real() {
        return Float.intBitsToFloat(word());
    }

    private float[] reals(int n) {
        room(n, 4);
        float[] v = new float[n];
        for (int i = 0; i < n; i++) {
            v[i] = real();
        }
        return v;
    }

    private int rgb() {
        int r = octet();
        int g = octet();
        return r << 16 | g << 8 | octet();
    }

    private int rgba() {
        int c = rgb();
        return octet() << 24 | c;
    }

    // Whether n of so many bytes each are there, before there's an array for them
    private int room(int n, int each) {
        if (n < 0 || n > (end - at) / each) {
            throw new IndexOutOfBoundsException();
        }
        return n;
    }

    private byte[] octets() {
        byte[] b = new byte[room(word(), 1)];
        System.arraycopy(data, at, b, 0, b.length);
        at += b.length;
        return b;
    }

    // An object that's been before; the header is 1
    private Object3D object() {
        int i = word();
        if (i == 0) {
            return null;
        }
        if (i < 2 || i - 2 >= count) {
            throw new IndexOutOfBoundsException();
        }
        used[i - 2] = true;
        return objects[i - 2];
    }

    // --- The file

    private Object3D[] scene(byte[] file, int from) throws IOException {
        int next = from + MARK.length;
        int last = file.length;
        boolean first = true;
        while (next < last) {
            data = file;
            at = next;
            end = last;
            int packed = octet();
            int length = word();
            int size = word();
            if (packed > 1 || length < 13 || length > last - next) {
                throw new IOException(name);
            }
            int body = at;
            next += length;
            if (size == 0) {
                continue;
            }
            if (packed == 1) {
                data = Render.inflate(file, body, length - 13, size);
                if (data == null) {
                    throw new IOException(name);
                }
                at = 0;
                end = size;
            } else {
                end = next - 4;
            }
            for (int all = end; at < all;) {
                int kind = octet();
                int bytes = word();
                if (bytes < 0 || bytes > all - at) {
                    throw new IOException(name);
                }
                end = at + bytes;
                if (first) {
                    if (kind != 0 || octet() != 1 || octet() != 0) {
                        throw new IOException(name);
                    }
                    flag();
                    int total = word();
                    if (total < 0 || total > file.length - from) {
                        throw new IOException(name);
                    }
                    last = from + total;
                    first = false;
                } else {
                    put(kind == 255 ? outside() : read(kind));
                }
                at = end;
                end = all;
            }
            data = null;
        }
        int roots = 0;
        for (int i = 0; i < count; i++) {
            roots += used[i] ? 0 : 1;
        }
        if (count == 0) {
            throw new IOException(name);
        }
        Object3D[] all = new Object3D[roots];
        for (int i = 0, to = 0; i < count; i++) {
            if (!used[i]) {
                all[to++] = objects[i];
            }
        }
        return all;
    }

    private void put(Object3D o) {
        if (count == objects.length) {
            Object3D[] more = new Object3D[count * 2];
            boolean[] moreUsed = new boolean[count * 2];
            System.arraycopy(objects, 0, more, 0, count);
            System.arraycopy(used, 0, moreUsed, 0, count);
            objects = more;
            used = moreUsed;
        }
        objects[count++] = o;
    }

    private Object3D outside() throws IOException {
        int from = at;
        while (octet() != 0) {
        }
        String to = new String(data, from, at - from - 1, "UTF-8");
        if (!to.startsWith("/") && name != null && to.indexOf(':') < 0) {
            to = name.substring(0, name.lastIndexOf('/') + 1) + to;
        }
        return load(to, depth + 1)[0];
    }

    // --- Objects

    private void about() {
        userID = word();
        tracks = new AnimationTrack[room(word(), 4)];
        for (int i = 0; i < tracks.length; i++) {
            tracks[i] = (AnimationTrack) object();
        }
        userObject = null;
        for (int n = room(word(), 8); n > 0; n--) {
            if (userObject == null) {
                userObject = new Hashtable();
            }
            Integer id = new Integer(word());
            Object3D.check(userObject.put(id, octets()) == null);
        }
    }

    private Object3D begun(Object3D o) {
        o.userID = userID;
        o.userObject = userObject;
        for (int i = 0; i < tracks.length; i++) {
            o.addAnimationTrack(tracks[i]);
        }
        return o;
    }

    private void aboutPlace() {
        about();
        parts = null;
        matrix = null;
        if (flag()) {
            parts = reals(10);
        }
        if (flag()) {
            matrix = reals(16);
        }
    }

    private void placed(Transformable t) {
        begun(t);
        if (parts != null) {
            t.setTranslation(parts[0], parts[1], parts[2]);
            t.setScale(parts[3], parts[4], parts[5]);
            t.setOrientation(parts[6], parts[7], parts[8], parts[9]);
        }
        if (matrix != null) {
            Transform m = new Transform();
            m.set(matrix);
            t.setTransform(m);
        }
    }

    private boolean rendering;
    private boolean picking;
    private int alpha;
    private int scope;
    private int zTarget;
    private int yTarget;
    private Node zRef;
    private Node yRef;

    private void aboutNode() {
        aboutPlace();
        rendering = flag();
        picking = flag();
        alpha = octet();
        scope = word();
        zTarget = Node.NONE;
        yTarget = Node.NONE;
        zRef = null;
        yRef = null;
        if (flag()) {
            zTarget = octet();
            yTarget = octet();
            zRef = kept();
            yRef = kept();
        }
    }

    // (Being aligned to doesn't make a node part of the scene)
    private Node kept() {
        int from = at;
        int i = word();
        at = from;
        boolean before = i >= 2 && i - 2 < count && used[i - 2];
        Node n = (Node) object();
        if (n != null) {
            used[i - 2] = before;
        }
        return n;
    }

    private Node node(Node n) {
        placed(n);
        n.rendering = rendering;
        n.picking = picking;
        n.alpha = alpha / 255f;
        n.scope = scope;
        n.setAlignment(zRef, zTarget, yRef, yTarget);
        return n;
    }

    private IndexBuffer[] submeshes;
    private Appearance[] appearances;

    private VertexBuffer aboutMesh() {
        aboutNode();
        VertexBuffer v = (VertexBuffer) object();
        int n = room(word(), 8);
        submeshes = new IndexBuffer[n];
        appearances = new Appearance[n];
        for (int i = 0; i < n; i++) {
            submeshes[i] = (IndexBuffer) object();
            appearances[i] = (Appearance) object();
        }
        return v;
    }

    private void children(Group g) {
        for (int n = room(word(), 4); n > 0; n--) {
            g.addChild((Node) object());
        }
    }

    private Object3D read(int kind) throws IOException {
        switch (kind) {
        case 1: {
            about();
            AnimationController c = new AnimationController();
            begun(c);
            c.speed = real();
            c.setWeight(real());
            int start = word();
            c.setActiveInterval(start, word());
            float time = real();
            c.setPosition(time, word());
            return c;
        }
        case 2: {
            about();
            KeyframeSequence k = (KeyframeSequence) object();
            AnimationController c = (AnimationController) object();
            AnimationTrack t = new AnimationTrack(k, word());
            t.setController(c);
            return begun(t);
        }
        case 3: {
            about();
            Appearance a = new Appearance();
            begun(a);
            a.setLayer((byte) octet());
            a.compositingMode = (CompositingMode) object();
            a.fog = (Fog) object();
            a.polygonMode = (PolygonMode) object();
            a.material = (Material) object();
            int n = room(word(), 4);
            for (int i = 0; i < n; i++) {
                a.setTexture(i, (Texture2D) object());
            }
            return a;
        }
        case 4: {
            about();
            Background b = new Background();
            begun(b);
            b.color = rgba();
            b.setImage((Image2D) object());
            int x = octet();
            b.setImageMode(x, octet());
            x = word();
            int y = word();
            int width = word();
            b.setCrop(x, y, width, word());
            b.depthClear = flag();
            b.colorClear = flag();
            return b;
        }
        case 5: {
            aboutNode();
            Camera c = new Camera();
            node(c);
            int type = octet();
            Object3D.check(type >= Camera.GENERIC && type <= Camera.PERSPECTIVE);
            if (type == Camera.GENERIC) {
                Transform t = new Transform();
                t.set(reals(16));
                c.setGeneric(t);
            } else {
                float[] f = reals(4);
                if (type == Camera.PARALLEL) {
                    c.setParallel(f[0], f[1], f[2], f[3]);
                } else {
                    c.setPerspective(f[0], f[1], f[2], f[3]);
                }
            }
            return c;
        }
        case 6: {
            about();
            CompositingMode c = new CompositingMode();
            begun(c);
            c.depthTest = flag();
            c.depthWrite = flag();
            c.colorWrite = flag();
            c.alphaWrite = flag();
            c.setBlending(octet());
            c.threshold = octet() / 255f;
            float factor = real();
            c.setDepthOffset(factor, real());
            return c;
        }
        case 7: {
            about();
            Fog f = new Fog();
            begun(f);
            f.color = rgb();
            f.setMode(octet());
            if (f.mode == Fog.EXPONENTIAL) {
                f.setDensity(real());
            } else {
                float near = real();
                f.setLinear(near, real());
            }
            return f;
        }
        case 8: {
            about();
            PolygonMode p = new PolygonMode();
            begun(p);
            p.setCulling(octet());
            p.setShading(octet());
            p.setWinding(octet());
            p.twoSided = flag();
            p.local = flag();
            p.perspective = flag();
            return p;
        }
        case 9: {
            aboutNode();
            Group g = new Group();
            node(g);
            children(g);
            return g;
        }
        case 10:
            return image();
        case 11:
            return strips();
        case 12: {
            aboutNode();
            Light l = new Light();
            node(l);
            float[] f = reals(3);
            l.setAttenuation(f[0], f[1], f[2]);
            l.color = rgb();
            l.setMode(octet());
            l.intensity = real();
            l.setSpotAngle(real());
            l.setSpotExponent(real());
            return l;
        }
        case 13: {
            about();
            Material m = new Material();
            begun(m);
            m.ambient = rgb();
            m.diffuse = rgba();
            m.emissive = rgb();
            m.specular = rgb();
            m.setShininess(real());
            m.tracking = flag();
            return m;
        }
        case 14: {
            VertexBuffer v = aboutMesh();
            return node(new Mesh(v, submeshes, appearances));
        }
        case 15: {
            VertexBuffer v = aboutMesh();
            int n = room(word(), 8);
            VertexBuffer[] targets = new VertexBuffer[n];
            float[] weights = new float[n];
            for (int i = 0; i < n; i++) {
                targets[i] = (VertexBuffer) object();
                weights[i] = real();
            }
            MorphingMesh m = new MorphingMesh(v, targets, submeshes, appearances);
            m.setWeights(weights);
            return node(m);
        }
        case 16: {
            VertexBuffer v = aboutMesh();
            SkinnedMesh m = new SkinnedMesh(v, submeshes, appearances, (Group) object());
            node(m);
            for (int n = room(word(), 16); n > 0; n--) {
                Node bone = (Node) object();
                int first = word();
                int vertices = word();
                m.addTransform(bone, word(), first, vertices);
            }
            return m;
        }
        case 17: {
            aboutPlace();
            Texture2D t = new Texture2D((Image2D) object());
            placed(t);
            t.color = rgb();
            t.setBlending(octet());
            int s = octet();
            t.setWrapping(s, octet());
            int level = octet();
            t.setFiltering(level, octet());
            return t;
        }
        case 18: {
            aboutNode();
            Image2D i = (Image2D) object();
            Appearance a = (Appearance) object();
            Sprite3D s = new Sprite3D(flag(), i, a);
            node(s);
            int x = word();
            int y = word();
            int width = word();
            s.setCrop(x, y, width, word());
            return s;
        }
        case 19:
            return keyframes();
        case 20:
            return vertices();
        case 21: {
            about();
            VertexBuffer b = new VertexBuffer();
            begun(b);
            b.color = rgba();
            VertexArray a = (VertexArray) object();
            float[] bias = reals(3);
            b.setPositions(a, real(), bias);
            b.setNormals((VertexArray) object());
            b.setColors((VertexArray) object());
            int n = room(word(), 20);
            for (int i = 0; i < n; i++) {
                a = (VertexArray) object();
                bias = reals(3);
                b.setTexCoords(i, a, real(), bias);
            }
            return b;
        }
        case 22: {
            aboutNode();
            World w = new World();
            node(w);
            children(w);
            w.camera = (Camera) object();
            w.background = (Background) object();
            return w;
        }
        default:
            throw new IOException(name);
        }
    }

    private Object3D image() {
        about();
        int format = octet();
        boolean mutable = flag();
        int width = word();
        int height = word();
        if (mutable) {
            return begun(new Image2D(format, width, height));
        }
        byte[] palette = octets();
        byte[] pixels = octets();
        return begun(palette.length > 0 ? new Image2D(format, width, height, pixels, palette) : new Image2D(format, width, height, pixels));
    }

    private int index(int size) {
        return size == 0 ? word() : size == 1 ? octet() : half();
    }

    private Object3D strips() {
        about();
        int how = octet();
        int size = how & 127;
        Object3D.check(size < 3);
        int first = 0;
        int[] indices = null;
        if (how < 128) {
            first = index(size);
        } else {
            indices = new int[room(word(), size == 0 ? 4 : size)];
            for (int i = 0; i < indices.length; i++) {
                indices[i] = index(size);
            }
        }
        int[] lengths = new int[room(word(), 4)];
        for (int i = 0; i < lengths.length; i++) {
            lengths[i] = word();
        }
        return begun(indices == null ? new TriangleStripArray(first, lengths) : new TriangleStripArray(indices, lengths));
    }

    private Object3D keyframes() {
        about();
        int way = octet();
        int repeat = octet();
        int how = octet();
        int duration = word();
        int first = word();
        int last = word();
        int parts = word();
        int n = word();
        Object3D.check(how < 3 && parts > 0 && parts < 1 << 16);
        room(n, 4 + parts * (how == 0 ? 4 : how));
        KeyframeSequence k = new KeyframeSequence(n, parts, way);
        begun(k);
        k.setRepeatMode(repeat);
        k.setDuration(duration);
        k.setValidRange(first, last);
        float[] bias = how == 0 ? null : reals(parts);
        float[] scale = how == 0 ? null : reals(parts);
        float[] v = new float[parts];
        for (int i = 0; i < n; i++) {
            int time = word();
            for (int j = 0; j < parts; j++) {
                v[j] = how == 0 ? real() : bias[j] + scale[j] * (how == 1 ? octet() / 255f : half() / 65535f);
            }
            k.setKeyframe(i, time, v);
        }
        return k;
    }

    private Object3D vertices() {
        about();
        int size = octet();
        int parts = octet();
        int how = octet();
        int n = half();
        Object3D.check(how < 2);
        VertexArray a = new VertexArray(n, parts, size);
        begun(a);
        short[] v = a.values;
        int all = room(n * parts, size);
        byte[] d = data;
        int from = at;
        if (size == 1) {
            for (int i = 0; i < all; i++) {
                v[i] = d[from++];
            }
        } else {
            for (int i = 0; i < all; i++, from += 2) {
                v[i] = (short) (d[from] & 255 | d[from + 1] << 8);
            }
        }
        if (how == 1) {
            for (int i = parts; i < all; i++) {
                v[i] = (short) (size == 1 ? (byte) (v[i] + v[i - parts]) : v[i] + v[i - parts]);
            }
        }
        return a;
    }
}
