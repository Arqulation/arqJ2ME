/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class Appearance extends Object3D {
    static final int UNITS = 2;

    int layer;
    Fog fog;
    PolygonMode polygonMode;
    CompositingMode compositingMode;
    Material material;
    final Texture2D[] textures = new Texture2D[UNITS];

    public Appearance() {
    }

    Object3D fresh() {
        Appearance a = new Appearance();
        a.layer = layer;
        a.fog = fog;
        a.polygonMode = polygonMode;
        a.compositingMode = compositingMode;
        a.material = material;
        System.arraycopy(textures, 0, a.textures, 0, UNITS);
        return a;
    }

    int references(Object3D[] to, int at) {
        at = add(to, add(to, add(to, add(to, super.references(to, at), compositingMode), fog), polygonMode), material);
        for (int i = 0; i < UNITS; i++) {
            at = add(to, at, textures[i]);
        }
        return at;
    }

    // When it's drawn: by layer, what's seen through after what isn't
    int order() {
        return layer * 2 + (compositingMode != null && compositingMode.blending != CompositingMode.REPLACE ? 1 : 0);
    }

    public void setLayer(int layer) {
        if (layer < -63 || layer > 63) {
            throw new IndexOutOfBoundsException();
        }
        this.layer = layer;
    }

    public int getLayer() {
        return layer;
    }

    public void setFog(Fog fog) {
        this.fog = fog;
    }

    public Fog getFog() {
        return fog;
    }

    public void setPolygonMode(PolygonMode mode) {
        polygonMode = mode;
    }

    public PolygonMode getPolygonMode() {
        return polygonMode;
    }

    public void setCompositingMode(CompositingMode mode) {
        compositingMode = mode;
    }

    public CompositingMode getCompositingMode() {
        return compositingMode;
    }

    public void setTexture(int index, Texture2D texture) {
        if (index < 0 || index >= UNITS) {
            throw new IndexOutOfBoundsException();
        }
        textures[index] = texture;
    }

    public Texture2D getTexture(int index) {
        if (index < 0 || index >= UNITS) {
            throw new IndexOutOfBoundsException();
        }
        return textures[index];
    }

    public void setMaterial(Material material) {
        this.material = material;
    }

    public Material getMaterial() {
        return material;
    }
}
