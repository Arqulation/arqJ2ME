/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.rms;

public interface RecordListener {
    void recordAdded(RecordStore store, int id);

    void recordChanged(RecordStore store, int id);

    void recordDeleted(RecordStore store, int id);
}
