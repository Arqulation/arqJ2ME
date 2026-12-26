/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class AnimationTrack extends Object3D {
    public static final int ALPHA = 256;
    public static final int AMBIENT_COLOR = 257;
    public static final int COLOR = 258;
    public static final int CROP = 259;
    public static final int DENSITY = 260;
    public static final int DIFFUSE_COLOR = 261;
    public static final int EMISSIVE_COLOR = 262;
    public static final int FAR_DISTANCE = 263;
    public static final int FIELD_OF_VIEW = 264;
    public static final int INTENSITY = 265;
    public static final int MORPH_WEIGHTS = 266;
    public static final int NEAR_DISTANCE = 267;
    public static final int ORIENTATION = 268;
    public static final int PICKABILITY = 269;
    public static final int SCALE = 270;
    public static final int SHININESS = 271;
    public static final int SPECULAR_COLOR = 272;
    public static final int SPOT_ANGLE = 273;
    public static final int SPOT_EXPONENT = 274;
    public static final int TRANSLATION = 275;
    public static final int VISIBILITY = 276;

    // How many numbers each takes, 0 for any
    private static final byte[] PARTS = { 1, 3, 3, 4, 1, 3, 3, 1, 1, 1, 0, 1, 4, 1, 3, 1, 3, 1, 1, 3, 1 };

    final KeyframeSequence sequence;
    final int property;
    AnimationController controller;

    public AnimationTrack(KeyframeSequence sequence, int property) {
        int parts = sequence.parts;
        check(property >= ALPHA && property <= VISIBILITY);
        int wanted = PARTS[property - ALPHA];
        check(wanted == 0 || parts == wanted || property == CROP && parts == 2 || property == SCALE && parts == 1);
        this.sequence = sequence;
        this.property = property;
    }

    Object3D fresh() {
        AnimationTrack t = new AnimationTrack(sequence, property);
        t.controller = controller;
        return t;
    }

    int references(Object3D[] to, int at) {
        return add(to, add(to, super.references(to, at), sequence), controller);
    }

    public void setController(AnimationController controller) {
        this.controller = controller;
    }

    public AnimationController getController() {
        return controller;
    }

    public KeyframeSequence getKeyframeSequence() {
        return sequence;
    }

    public int getTargetProperty() {
        return property;
    }
}
