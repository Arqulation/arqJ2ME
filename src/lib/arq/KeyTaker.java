/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

// A form of a maker's that sees keys before its items do
public interface KeyTaker {
    boolean takes(int code);
}
