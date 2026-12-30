/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.sprintpcs.media;

public interface PlayerListener {
    int AUDIO_DEVICE_UNAVAILABLE = 0;
    int END_OF_DATA = 1;
    int ERROR = 2;
    int STARTED = 3;
    int STOPPED = 4;
    int PAUSED = 5;
    int RESUME = 6;
    int PREEMPTED = 7;

    void playerUpdate(int event, Object data);
}
