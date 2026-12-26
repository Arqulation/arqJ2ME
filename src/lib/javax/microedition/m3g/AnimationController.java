/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class AnimationController extends Object3D {
    int start;
    int end;
    float speed = 1;
    float weight = 1;
    float sequenceTime;
    int worldTime;

    public AnimationController() {
    }

    Object3D fresh() {
        return new AnimationController();
    }

    Object3D copy() {
        AnimationController c = (AnimationController) super.copy();
        c.start = start;
        c.end = end;
        c.speed = speed;
        c.weight = weight;
        c.sequenceTime = sequenceTime;
        c.worldTime = worldTime;
        return c;
    }

    boolean active(int time) {
        return start == end || time >= start && time < end;
    }

    // How long until it may change something
    int valid(int time) {
        if (active(time)) {
            return speed == 0 ? start == end ? Integer.MAX_VALUE : end - time : 0;
        }
        return time < start && start - time > 0 ? start - time : Integer.MAX_VALUE;
    }

    public void setActiveInterval(int start, int end) {
        check(start <= end);
        this.start = start;
        this.end = end;
    }

    public int getActiveIntervalStart() {
        return start;
    }

    public int getActiveIntervalEnd() {
        return end;
    }

    public void setSpeed(float speed, int worldTime) {
        sequenceTime = getPosition(worldTime);
        this.worldTime = worldTime;
        this.speed = speed;
    }

    public float getSpeed() {
        return speed;
    }

    public void setPosition(float sequenceTime, int worldTime) {
        this.sequenceTime = sequenceTime;
        this.worldTime = worldTime;
    }

    public float getPosition(int worldTime) {
        return sequenceTime + speed * (worldTime - this.worldTime);
    }

    public int getRefWorldTime() {
        return worldTime;
    }

    public void setWeight(float weight) {
        check(weight >= 0);
        this.weight = weight;
    }

    public float getWeight() {
        return weight;
    }
}
