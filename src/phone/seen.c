/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// The picture files read last, as their dots: there are games that read the same ones again for every frame they draw, and
// the trials for a game's screen all read the same. What a game gets is the same with and without it.

#include "phone/phone.h"

#include "miniz.h"

#include <pthread.h>
#include <stdlib.h>

enum { MOST_SEEN = 64, MOST_KEPT = 12 << 20, WORTH = 1024 };   // (dots; fewer are read as fast as found)

static struct Seen seen[MOST_SEEN];
static size_t kept;           // bytes of dots
static uint32_t turn;
static int holders;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static void drop(struct Seen* s) {
	kept -= s->pixels ? (size_t) s->width * (size_t) s->height * sizeof(*s->pixels) : 0;
	free(s->data);
	free(s->pixels);
	*s = (struct Seen) { 0 };
}

void picturesHold(bool more) {
	pthread_mutex_lock(&lock);
	holders += more ? 1 : -1;
	for (int i = 0; i < MOST_SEEN && !holders; i++) {
		drop(&seen[i]);
	}
	pthread_mutex_unlock(&lock);
}

const struct Seen* pictureSeen(const uint8_t* data, size_t size) {
	uint32_t const sum = (uint32_t) mz_crc32(MZ_CRC32_INIT, data, size);
	struct Seen* found = NULL;
	pthread_mutex_lock(&lock);
	for (int i = 0; i < MOST_SEEN && !found; i++) {
		struct Seen* const s = &seen[i];
		if (s->pixels && s->sum == sum && s->size == size && !memcmp(s->data, data, size)) {
			found = s;
			s->users++;
			s->turn = ++turn;
		}
	}
	pthread_mutex_unlock(&lock);
	if (found) {
		return found;
	}
	struct Seen fresh = { .sum = sum, .size = size };
	fresh.pixels = phonePng(data, size, &fresh.width, &fresh.height, &fresh.alpha);
	fresh.pixels = fresh.pixels ? fresh.pixels : phoneJpeg(data, size, &fresh.width, &fresh.height);
	fresh.pixels = fresh.pixels ? fresh.pixels : phoneGif(data, size, &fresh.width, &fresh.height, &fresh.alpha);
	fresh.pixels = fresh.pixels ? fresh.pixels : phoneBmp(data, size, &fresh.width, &fresh.height);
	if (!fresh.pixels) {
		return NULL;
	}
	size_t const bytes = (size_t) fresh.width * (size_t) fresh.height * sizeof(*fresh.pixels);
	struct Seen* place = NULL;
	fresh.data = bytes >= WORTH * sizeof(*fresh.pixels) && bytes <= MOST_KEPT / 2 ? malloc(size) : NULL;
	if (fresh.data) {
		memcpy(fresh.data, data, size);
		pthread_mutex_lock(&lock);
		// Room for it: the ones not asked for longest go
		for (;;) {
			struct Seen* oldest = NULL;
			place = NULL;
			for (int i = 0; i < MOST_SEEN; i++) {
				struct Seen* const s = &seen[i];
				place = s->pixels ? place : s;
				oldest = s->pixels && !s->users && (!oldest || s->turn < oldest->turn) ? s : oldest;
			}
			if ((place && kept + bytes <= MOST_KEPT) || !oldest) {
				break;
			}
			drop(oldest);
		}
		if (place && kept + bytes <= MOST_KEPT && holders) {
			kept += bytes;
			fresh.users = 1;
			fresh.turn = ++turn;
			*place = fresh;
		} else {
			place = NULL;
		}
		pthread_mutex_unlock(&lock);
	}
	if (!place && (place = malloc(sizeof(*place)))) {   // (on its own, until it's let go of)
		free(fresh.data);
		fresh.data = NULL;
		fresh.alone = true;
		*place = fresh;
	} else if (!place) {
		free(fresh.data);
		free(fresh.pixels);
	}
	return place;
}

void pictureDone(const struct Seen* picture) {
	struct Seen* const s = (struct Seen*) (uintptr_t) picture;
	if (s && s->alone) {
		free(s->pixels);
		free(s);
	} else if (s) {
		pthread_mutex_lock(&lock);
		s->users--;
		pthread_mutex_unlock(&lock);
	}
}
