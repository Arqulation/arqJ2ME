/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ARQ_J2ME_PACKAGE_H
#define ARQ_J2ME_PACKAGE_H

// A game as it's given: its .jar, with the .jad (the descriptor phones downloaded first) when there is one.
// Both name the game's attributes, the .jar in its manifest.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct Package {
	uint8_t* jar;
	size_t jarSize;
	char* descriptor;           // the .jad's text, NULL without one
	char* manifest;
};

// From a file's bytes: a .jar, or a .zip with a .jar and perhaps its .jad inside. False when there's no .jar
// in it, with error a string that says why.
bool packageOpen(struct Package* package, const uint8_t* data, size_t size, const char** error);
// A .jad that came beside the .jar
void packageDescribe(struct Package* package, const uint8_t* jad, size_t size);
void packageClose(struct Package* package);
// The CRC-32s of its files, 0 for a .jad there isn't
void packageSums(const struct Package* package, uint32_t* jar, uint32_t* jad);
// An attribute's value in room, cut to fit; the descriptor's before the manifest's. False when neither has it.
bool packageAttribute(const struct Package* package, const char* name, char* room, size_t size);
// Whether it can be played by touch. Only by touch: there's nothing in it that a key could reach
enum Touch { TOUCH_NONE, TOUCH_TOO, TOUCH_ONLY };
enum Touch packageTouch(const struct Package* package);

#endif
