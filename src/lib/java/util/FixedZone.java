/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

// A time zone that's always as far from GMT. The machine's clock starts at the player's own time, so the
// default one is GMT.
final class FixedZone extends TimeZone {
    private final String id;
    private final int offset;

    FixedZone(String id, int offset) {
        this.id = id;
        this.offset = offset;
    }

    public int getOffset(int era, int year, int month, int day, int dayOfWeek, int ms) {
        return offset;
    }

    public int getRawOffset() {
        return offset;
    }

    public boolean useDaylightTime() {
        return false;
    }

    public String getID() {
        return id;
    }
}
