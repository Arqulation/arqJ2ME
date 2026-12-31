/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

// What arqJ2ME adds to the shared app (app-hooks.h has what each hook is for): only that it's the app.

#include "app-hooks.h"

bool inApp = true;   // (for libretro.c)

const struct AppHooks appHooks = { 0 };
