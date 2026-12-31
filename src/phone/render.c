/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Drawing in 3D, for javax/microedition/m3g (src/lib's arq/Render, which says what's in the arrays a call is given).
//
// A strip's vertices are moved to the camera's side, lit, cut to what's in view and drawn a row at a time. Only sums,
// products, quotients and square roots are used on fractions, which every host rounds alike, and a triangle's edges and
// the dots along a row are in whole numbers, so a picture is the same everywhere. Nothing's trusted: every array's size
// is checked against what's asked of it before anything's drawn.

#include "phone/phone.h"
#include "vm/internal.h"

#include <math.h>
#include <stdlib.h>
#include <miniz.h>

#define NATIVE(name) static enum NativeDone name(struct Vm* vm, int32_t* args)
#define REF(n) ((Ref) args[n])
#define INLINE static inline __attribute__((always_inline))

// As in Render.java
enum { PIXELS, DEPTH, INDICES, LENGTHS, POSITIONS, NORMALS, COLORS, COORDS, IMAGE = 9, OBJECTS = 13 };
enum {
	STRIDE = 0, CLIP = 1, VIEW = 5, VERTICES = 9, COLOR_PARTS, COLOR, CULL, CLOCKWISE, FLAT, TWO_SIDED, LOCAL, LIT, TRACKING, LIGHTS, BLEND, WRITE,
	FOG, FOG_COLOR, OPAQUE, CROP, TEXTURE = 29, TEXTURE_SIZE = 9, INTS = 47,
};
enum {
	MODELVIEW = 0, PROJECTION = 16, RANGE = 32, SCALE = 34, COORD_SCALE = 38, COORD_SIZE = 20, AMBIENT = 78, DIFFUSE = 81, EMISSIVE = 85,
	SPECULAR = 88, SHININESS = 91, FOG_RANGE = 92, THRESHOLD = 95, OFFSET = 96, ALPHA = 98, PLACE = 78, LIGHT = 100, LIGHT_SIZE = 16,
	MOST_LIGHTS = 8, FLOATS = LIGHT + LIGHT_SIZE * MOST_LIGHTS,
};
enum { WRITE_TEST = 1, WRITE_DEPTH = 2, WRITE_COLOR = 4, WRITE_ALPHA = 8 };
enum { BLEND_ALPHA = 64, BLEND_ADD, BLEND_MODULATE, BLEND_MODULATE2, BLEND_REPLACE, BLEND_TAKEN };
enum { FOG_EXPONENTIAL = 80 };
enum { FORMAT_ALPHA = 96, FORMAT_LUMINANCE, FORMAT_LUMINANCE_ALPHA, FORMAT_RGB, FORMAT_RGBA };
enum { LIGHT_AMBIENT = 128, LIGHT_DIRECTIONAL, LIGHT_OMNI, LIGHT_SPOT };
enum { FUNC_ADD = 224, FUNC_BLEND, FUNC_DECAL, FUNC_MODULATE, FUNC_REPLACE };

enum {
	UNITS = 2,
	DEEPEST = 0xFFFFFF,         // the depth buffer's farthest
	MOST_SIDE = 4096,           // of a target or a viewport
	SUB = 4, ONE = 1 << SUB,    // a dot in the parts corners are placed by
	RUN = 16,                   // dots between which what's drawn changes evenly
	COORD_BITS = 12,            // of a texture's dot
};

// --- Arrays

static void* array(const struct Vm* vm, Ref ref, unsigned type, uint32_t* length) {
	*length = 0;
	return ref && typeOf(vm, ref) == TYPE(type, 1) ? (void*) arrayData(vm, ref, length) : NULL;
}

static float* floats(const struct Vm* vm, Ref ref, uint32_t least) {
	uint32_t length;
	float* const v = array(vm, ref, T_FLOAT, &length);
	return length >= least ? v : NULL;
}

struct Call {
	struct Vm* vm;
	Ref objects;
	const int32_t* i;
	const float* f;
	uint32_t* pixels;
	int32_t* depth;             // NULL for none
	int64_t stride;
	int64_t x0, y0, x1, y1;     // what may be drawn on
};

static Ref objectAt(const struct Call* c, int i) { return get32(c->vm, c->objects + ARRAY_HEADER + 4 * (uint32_t) i); }

static enum NativeDone bad(struct Vm* vm) { return throwNew(vm, "java/lang/IllegalStateException", NULL); }

// false when there's nothing to draw on
static bool begin(struct Vm* vm, const int32_t* args, bool fractions, struct Call* c) {
	uint32_t n, pixels, depth;
	c->vm = vm;
	c->objects = REF(0);
	if (!c->objects || TYPE_DIMS(typeOf(vm, c->objects)) != 1 || TYPE_ID(typeOf(vm, c->objects)) < FIRST_CLASS || !arrayData(vm, c->objects, &n) || n < OBJECTS) {
		return false;
	}
	c->i = array(vm, REF(1), T_INT, &n);
	if (n < INTS) {
		return false;
	}
	c->f = fractions ? floats(vm, REF(2), FLOATS) : NULL;
	c->pixels = array(vm, objectAt(c, PIXELS), T_INT, &pixels);
	c->depth = array(vm, objectAt(c, DEPTH), T_INT, &depth);
	c->stride = c->i[STRIDE];
	if ((fractions && !c->f) || !pixels || c->stride <= 0 || c->stride > 1 << 20) {
		return false;
	}
	int64_t const rows = pixels / c->stride;
	c->x0 = c->i[CLIP] > 0 ? c->i[CLIP] : 0;
	c->y0 = c->i[CLIP + 1] > 0 ? c->i[CLIP + 1] : 0;
	c->x1 = c->i[CLIP + 2] < c->stride ? c->i[CLIP + 2] : c->stride;
	c->y1 = c->i[CLIP + 3] < rows ? c->i[CLIP + 3] : rows;
	if (depth < pixels) {
		c->depth = NULL;
	}
	return c->x0 < c->x1 && c->y0 < c->y1;
}

// --- Fractions

static float limited(float v, float low, float high) { return v > low ? v < high ? v : high : low; }   // (low for what isn't a number)

static int32_t whole(float v, int32_t most) {   // the nearest, within most of 0
	float const x = limited(v, (float) -most, (float) most);
	int32_t const n = (int32_t) x;
	float const rest = x - (float) n;
	return rest >= 0.5f ? n + 1 : rest < -0.5f ? n - 1 : n;
}

// e to the x, for x to 0
static float exponential(double x) {
	if (!(x > -80)) {
		return 0;
	}
	if (x >= 0) {
		return 1;
	}
	int const n = (int) (x * 1.4426950408889634 - 0.5);
	double const r = x - n * 0.6931471805599453;
	double const v = 1 + r * (1 + r * (1.0 / 2 + r * (1.0 / 6 + r * (1.0 / 24 + r * (1.0 / 120 + r * (1.0 / 720 + r / 5040))))));
	uint64_t const bits = (uint64_t) (1023 + n) << 52;
	double scale;
	memcpy(&scale, &bits, 8);
	return (float) (v * scale);
}

// b to the e, for b to 1 and e from 0
static float power(float base, float e) {
	if (e == 0 || base >= 1) {
		return 1;
	}
	if (!(base > 1e-30f)) {
		return 0;
	}
	double b = base;
	uint64_t bits;
	memcpy(&bits, &b, 8);
	int n = (int) (bits >> 52) - 1023;
	bits = (bits & 0xFFFFFFFFFFFFF) | (uint64_t) 1023 << 52;
	memcpy(&b, &bits, 8);
	if (b > 1.4142135623730951) {
		b *= 0.5;
		n++;
	}
	double const t = (b - 1) / (b + 1), t2 = t * t;
	double const l = 2 * t * (1 + t2 * (1.0 / 3 + t2 * (1.0 / 5 + t2 * (1.0 / 7 + t2 * (1.0 / 9 + t2 / 11)))));
	return exponential(e * (l + n * 0.6931471805599453));
}

static void product(float* out, const float* a, const float* b) {
	float m[16];
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			m[i * 4 + j] = a[i * 4] * b[j] + a[i * 4 + 1] * b[4 + j] + a[i * 4 + 2] * b[8 + j] + a[i * 4 + 3] * b[12 + j];
		}
	}
	memcpy(out, m, sizeof(m));
}

static bool inverse(float* out, const float* from) {
	double m[4][8];
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			m[i][j] = from[i * 4 + j];
			m[i][4 + j] = i == j;
		}
	}
	for (int i = 0; i < 4; i++) {
		int best = i;
		for (int j = i + 1; j < 4; j++) {
			best = fabs(m[j][i]) > fabs(m[best][i]) ? j : best;
		}
		double const top = m[best][i];
		if (!(fabs(top) > 1e-30) || !(fabs(top) < 1e30)) {
			return false;
		}
		for (int k = 0; k < 8; k++) {
			double const v = m[best][k];
			m[best][k] = m[i][k];
			m[i][k] = v / top;
		}
		for (int j = 0; j < 4; j++) {
			double const by = m[j][i];
			if (j != i && by != 0) {
				for (int k = 0; k < 8; k++) {
					m[j][k] -= by * m[i][k];
				}
			}
		}
	}
	for (int i = 0; i < 16; i++) {
		out[i] = (float) m[i / 4][4 + i % 4];
	}
	return true;
}

static void normalize(float* v) {
	float const size = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
	if (size > 0) {
		float const by = 1 / sqrtf(size);
		v[0] *= by;
		v[1] *= by;
		v[2] *= by;
	}
}

static float dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// What turns normals: the matrix's cofactors, which are its inverse turned over but for their size
static void normalMatrix(float* n, const float* m) {
	n[0] = m[5] * m[10] - m[6] * m[9];
	n[1] = m[6] * m[8] - m[4] * m[10];
	n[2] = m[4] * m[9] - m[5] * m[8];
	n[3] = m[2] * m[9] - m[1] * m[10];
	n[4] = m[0] * m[10] - m[2] * m[8];
	n[5] = m[1] * m[8] - m[0] * m[9];
	n[6] = m[1] * m[6] - m[2] * m[5];
	n[7] = m[2] * m[4] - m[0] * m[6];
	n[8] = m[0] * m[5] - m[1] * m[4];
	if (m[0] * n[0] + m[1] * n[1] + m[2] * n[2] < 0) {
		for (int i = 0; i < 9; i++) {
			n[i] = -n[i];
		}
	}
}

// --- Vertices

// What a corner has besides its place; the texture's are S and T for each
enum { V_RED, V_GREEN, V_BLUE, V_ALPHA, V_FOG, V_COORDS, V_ALL = V_COORDS + 2 * UNITS };

struct Vertex {
	float x, y, z, w;           // before they're divided
	float v[V_ALL];
	float back[4];              // the colors of the other side, when that's lit for itself
	uint32_t out;               // a bit for each side of the view it's outside of
};

// Some of a vertex array, as floats
struct Source { const int16_t* shorts; const float* floats; int parts; };

static bool source(const struct Call* c, int which, int64_t count, int parts, struct Source* s) {
	uint32_t length;
	Ref const ref = objectAt(c, which);
	s->parts = parts;
	s->shorts = array(c->vm, ref, T_SHORT, &length);
	s->floats = NULL;
	if (!s->shorts) {
		s->floats = array(c->vm, ref, T_FLOAT, &length);
	}
	return parts > 0 && (s->shorts || s->floats) && count * parts <= length;
}

static inline float part(const struct Source* s, size_t at) { return s->shorts ? s->shorts[at] : s->floats[at]; }

struct Lit { float color[3][4]; };   // ambient, diffuse and specular, as each vertex has them

static void light(const struct Call* c, const float* at, const float* n, const float* own, float* to) {
	const float* const f = c->f;
	const float* const ambient = c->i[TRACKING] ? own : f + AMBIENT;
	const float* const diffuse = c->i[TRACKING] ? own : f + DIFFUSE;
	float sum[3] = { f[EMISSIVE], f[EMISSIVE + 1], f[EMISSIVE + 2] };
	int const lights = c->i[LIGHTS] < 0 ? 0 : c->i[LIGHTS] > MOST_LIGHTS ? MOST_LIGHTS : c->i[LIGHTS];
	bool const shiny = f[SPECULAR] > 0 || f[SPECULAR + 1] > 0 || f[SPECULAR + 2] > 0;
	for (int i = 0; i < lights; i++) {
		const float* const l = f + LIGHT + i * LIGHT_SIZE;
		int const mode = (int) limited(l[0], 0, 1000);
		if (mode == LIGHT_AMBIENT) {
			for (int j = 0; j < 3; j++) {
				sum[j] += ambient[j] * l[7 + j];
			}
			continue;
		}
		float toward[3] = { -l[4], -l[5], -l[6] };
		float strength = 1;
		if (mode != LIGHT_DIRECTIONAL) {
			for (int j = 0; j < 3; j++) {
				toward[j] = l[1 + j] - at[j];
			}
			float const far = sqrtf(dot(toward, toward)), fade = l[10] + far * (l[11] + far * l[12]);
			strength = fade > 0 ? 1 / fade : 1;
		}
		normalize(toward);
		if (mode == LIGHT_SPOT) {
			float way[3] = { -l[4], -l[5], -l[6] };
			normalize(way);
			float const cosine = dot(toward, way);
			if (cosine < l[13]) {
				continue;
			}
			strength *= power(cosine, l[14]);
		}
		float const facing = dot(n, toward);
		if (!(facing > 0)) {
			continue;
		}
		float shine = 0;
		if (shiny) {
			float half[3] = { 0, 0, 1 };
			if (c->i[LOCAL]) {
				memcpy(half, (float[3]) { -at[0], -at[1], -at[2] }, sizeof(half));
				normalize(half);
			}
			for (int j = 0; j < 3; j++) {
				half[j] += toward[j];
			}
			normalize(half);
			float const s = dot(n, half);
			shine = s > 0 || f[SHININESS] == 0 ? power(s, f[SHININESS]) : 0;
		}
		for (int j = 0; j < 3; j++) {
			sum[j] += strength * l[7 + j] * (diffuse[j] * facing + f[SPECULAR + j] * shine);
		}
	}
	for (int j = 0; j < 3; j++) {
		to[j] = limited(sum[j], 0, 1) * 255;
	}
	to[3] = limited(diffuse[3] * f[ALPHA], 0, 1) * 255;
}

// All of them, malloc'ed; NULL with an exception pending when they can't be
static struct Vertex* vertices(const struct Call* c, int64_t count, int units, float guard) {
	const float* const f = c->f;
	struct Source positions, normals, colors, coords[UNITS];
	if (!source(c, POSITIONS, count, 3, &positions)) {
		bad(c->vm);
		return NULL;
	}
	bool const hasNormals = source(c, NORMALS, count, 3, &normals), hasColors = source(c, COLORS, count, c->i[COLOR_PARTS] == 3 ? 3 : 4, &colors);
	bool hasCoords[UNITS] = { false };
	for (int u = 0; u < units; u++) {
		int const parts = c->i[TEXTURE + u * TEXTURE_SIZE + 8];
		hasCoords[u] = (parts == 2 || parts == 3) && source(c, COORDS + u, count, parts, &coords[u]);
	}
	struct Vertex* const all = malloc((size_t) count * sizeof(*all));
	if (!all) {
		throwNew(c->vm, "java/lang/OutOfMemoryError", NULL);
		return NULL;
	}
	float turn[9];
	normalMatrix(turn, f + MODELVIEW);
	const float* const m = f + MODELVIEW;
	const float* const p = f + PROJECTION;
	bool const lit = c->i[LIT], both = lit && c->i[TWO_SIDED];
	uint32_t const color = (uint32_t) c->i[COLOR];
	float const plain[4] = { (float) (color >> 16 & 255) / 255, (float) (color >> 8 & 255) / 255, (float) (color & 255) / 255, (float) (color >> 24) / 255 };
	// (One that's worked out already has its scale in it)
	float const scale = positions.floats ? 1 : f[SCALE];
	const float zero[3] = { 0 };
	const float* const bias = positions.floats ? zero : f + SCALE + 1;
	for (size_t i = 0; i < (size_t) count; i++) {
		struct Vertex* const v = &all[i];
		float const x = part(&positions, i * 3) * scale + bias[0], y = part(&positions, i * 3 + 1) * scale + bias[1],
			z = part(&positions, i * 3 + 2) * scale + bias[2];
		float e[4];
		for (int j = 0; j < 4; j++) {
			e[j] = m[j * 4] * x + m[j * 4 + 1] * y + m[j * 4 + 2] * z + m[j * 4 + 3];
		}
		v->x = p[0] * e[0] + p[1] * e[1] + p[2] * e[2] + p[3] * e[3];
		v->y = p[4] * e[0] + p[5] * e[1] + p[6] * e[2] + p[7] * e[3];
		v->z = p[8] * e[0] + p[9] * e[1] + p[10] * e[2] + p[11] * e[3];
		v->w = p[12] * e[0] + p[13] * e[1] + p[14] * e[2] + p[15] * e[3];
		// The low six bits for what's out of view, the rest for what has to be cut
		float const far = v->w * guard;
		v->out = (uint32_t) (v->x < -v->w) | (uint32_t) (v->x > v->w) << 1 | (uint32_t) (v->y < -v->w) << 2 | (uint32_t) (v->y > v->w) << 3
			| (uint32_t) !(v->z >= -v->w) << 4 | (uint32_t) !(v->z <= v->w) << 5 | (uint32_t) !(v->x >= -far) << 6 | (uint32_t) !(v->x <= far) << 7
			| (uint32_t) !(v->y >= -far) << 8 | (uint32_t) !(v->y <= far) << 9;

		float at[3] = { e[0], e[1], e[2] };
		if (e[3] != 1 && e[3] != 0) {
			at[0] /= e[3];
			at[1] /= e[3];
			at[2] /= e[3];
		}
		float own[4] = { plain[0], plain[1], plain[2], plain[3] };
		if (hasColors) {
			for (int j = 0; j < colors.parts; j++) {
				own[j] = colors.shorts ? (float) (uint8_t) colors.shorts[i * (size_t) colors.parts + (size_t) j] / 255
					: colors.floats[i * (size_t) colors.parts + (size_t) j];
			}
			own[3] = colors.parts == 4 ? own[3] : 1;
		}
		if (lit) {
			float n[3] = { 0, 0, 1 };
			if (hasNormals) {
				float const nx = part(&normals, i * 3), ny = part(&normals, i * 3 + 1), nz = part(&normals, i * 3 + 2);
				for (int j = 0; j < 3; j++) {
					n[j] = turn[j * 3] * nx + turn[j * 3 + 1] * ny + turn[j * 3 + 2] * nz;
				}
				normalize(n);
			}
			light(c, at, n, own, v->v);
			if (both) {
				light(c, at, (float[3]) { -n[0], -n[1], -n[2] }, own, v->back);
			}
		} else {
			own[3] *= f[ALPHA];
			for (int j = 0; j < 4; j++) {
				v->v[j] = limited(own[j], 0, 1) * 255;
			}
		}
		v->v[V_FOG] = 255;
		if (c->i[FOG]) {
			const float* const g = f + FOG_RANGE;
			float const away = -at[2];
			float const clear = c->i[FOG] == FOG_EXPONENTIAL ? exponential(-(double) g[2] * (away > 0 ? away : 0)) : g[1] != g[0] ? (g[1] - away) / (g[1] - g[0]) : away < g[1];
			v->v[V_FOG] = limited(clear, 0, 1) * 255;
		}
		for (int u = 0; u < UNITS; u++) {
			float* const to = v->v + V_COORDS + u * 2;
			to[0] = to[1] = 0;
			if (u >= units || !hasCoords[u]) {
				continue;
			}
			const float* const g = f + COORD_SCALE + u * COORD_SIZE;
			const float* const t = g + 4;
			float st[3] = { 0 };
			for (int j = 0; j < coords[u].parts; j++) {
				st[j] = part(&coords[u], i * (size_t) coords[u].parts + (size_t) j);
				st[j] = coords[u].floats ? st[j] : st[j] * g[0] + g[1 + j];
			}
			float const q = t[12] * st[0] + t[13] * st[1] + t[14] * st[2] + t[15];
			const int32_t* const image = c->i + TEXTURE + u * TEXTURE_SIZE;
			for (int j = 0; j < 2; j++) {
				float const s = t[j * 4] * st[0] + t[j * 4 + 1] * st[1] + t[j * 4 + 2] * st[2] + t[j * 4 + 3];
				to[j] = (q != 1 && q != 0 ? s / q : s) * (float) image[1 + j];
			}
		}
	}
	return all;
}

// --- Pictures

struct Texture {
	const uint8_t* data;
	const uint32_t* palette;
	int format, width, height, func;
	bool repeatS, repeatT, smooth;
	uint32_t color;
};

static bool texture(const struct Call* c, int unit, struct Texture* t) {
	static const uint8_t bytes[] = { 1, 1, 2, 3, 4 };
	const int32_t* const i = c->i + TEXTURE + unit * TEXTURE_SIZE;
	uint32_t length, colors;
	*t = (struct Texture) { .format = i[0], .width = i[1], .height = i[2], .repeatS = i[3], .repeatT = i[4], .smooth = i[5], .func = i[6],
		.color = (uint32_t) i[7] };
	if (t->format < FORMAT_ALPHA || t->format > FORMAT_RGBA) {
		return false;
	}
	t->data = array(c->vm, objectAt(c, IMAGE + unit * 2), T_BYTE, &length);
	t->palette = array(c->vm, objectAt(c, IMAGE + unit * 2 + 1), T_INT, &colors);
	int const each = t->palette ? 1 : bytes[t->format - FORMAT_ALPHA];
	return t->data && (!t->palette || colors >= 256) && t->width > 0 && t->height > 0 && (int64_t) t->width * t->height <= length / each;
}

INLINE uint32_t colorAt(const uint8_t* data, const uint32_t* palette, int format, size_t at) {
	if (palette) {
		return palette[data[at]];
	}
	const uint8_t* d;
	switch (format) {
	case FORMAT_ALPHA: return (uint32_t) data[at] << 24 | 0xFFFFFF;
	case FORMAT_LUMINANCE: return data[at] * 0x010101u | 0xFF000000;
	case FORMAT_LUMINANCE_ALPHA: d = data + at * 2; return d[0] * 0x010101u | (uint32_t) d[1] << 24;
	case FORMAT_RGB: d = data + at * 3; return 0xFF000000 | (uint32_t) d[0] << 16 | (uint32_t) d[1] << 8 | d[2];
	default: d = data + at * 4; return (uint32_t) d[3] << 24 | (uint32_t) d[0] << 16 | (uint32_t) d[1] << 8 | d[2];
	}
}

// Its sides are powers of two
INLINE int wrapped(int v, int size, bool repeat) { return repeat ? v & (size - 1) : v < 0 ? 0 : v >= size ? size - 1 : v; }

INLINE uint32_t texel(const struct Texture* t, int x, int y) {
	return colorAt(t->data, t->palette, t->format, (size_t) wrapped(y, t->height, t->repeatT) * (size_t) t->width + (size_t) wrapped(x, t->width, t->repeatS));
}

// a and b by n of 256
INLINE uint32_t between(uint32_t a, uint32_t b, uint32_t n) {
	uint32_t const low = ((a & 0xFF00FF) * (256 - n) + (b & 0xFF00FF) * n) >> 8 & 0xFF00FF;
	uint32_t const high = (a >> 8 & 0xFF00FF) * (256 - n) + (b >> 8 & 0xFF00FF) * n;
	return low | (high & 0xFF00FF00);
}

// s and t in parts of a dot
INLINE uint32_t sample(const struct Texture* t, int32_t s, int32_t v, bool smooth) {
	if (!smooth) {
		return texel(t, s >> COORD_BITS, v >> COORD_BITS);
	}
	s -= 1 << (COORD_BITS - 1);
	v -= 1 << (COORD_BITS - 1);
	int const x = s >> COORD_BITS, y = v >> COORD_BITS;
	uint32_t const across = (uint32_t) s >> (COORD_BITS - 8) & 255, down = (uint32_t) v >> (COORD_BITS - 8) & 255;
	return between(between(texel(t, x, y), texel(t, x + 1, y), across), between(texel(t, x, y + 1), texel(t, x + 1, y + 1), across), down);
}

INLINE uint32_t over255(uint32_t x) { return (x + 128 + ((x + 128) >> 8)) >> 8; }

struct Color { uint32_t r, g, b, a; };

// What a texture does to a color
INLINE struct Color textured(struct Color c, uint32_t t, int func, int format, uint32_t constant) {
	uint32_t const a = t >> 24, r = t >> 16 & 255, g = t >> 8 & 255, b = t & 255;
	bool const color = format != FORMAT_ALPHA, clear = format != FORMAT_LUMINANCE && format != FORMAT_RGB;
	if (func == FUNC_MODULATE) {
		return (struct Color) { color ? over255(c.r * r) : c.r, color ? over255(c.g * g) : c.g, color ? over255(c.b * b) : c.b, clear ? over255(c.a * a) : c.a };
	}
	if (func == FUNC_REPLACE) {
		return (struct Color) { color ? r : c.r, color ? g : c.g, color ? b : c.b, clear ? a : c.a };
	}
	if (func == FUNC_DECAL) {
		return color ? (struct Color) { over255(c.r * (255 - a) + r * a), over255(c.g * (255 - a) + g * a), over255(c.b * (255 - a) + b * a), c.a } : c;
	}
	if (color && func == FUNC_ADD) {
		c.r = c.r + r > 255 ? 255 : c.r + r;
		c.g = c.g + g > 255 ? 255 : c.g + g;
		c.b = c.b + b > 255 ? 255 : c.b + b;
	} else if (color) {
		c.r = over255(c.r * (255 - r) + (constant >> 16 & 255) * r);
		c.g = over255(c.g * (255 - g) + (constant >> 8 & 255) * g);
		c.b = over255(c.b * (255 - b) + (constant & 255) * b);
	}
	c.a = clear ? over255(c.a * a) : c.a;
	return c;
}

INLINE uint32_t least(uint32_t v) { return v > 255 ? 255 : v; }

// A color onto what's there
INLINE uint32_t blended(struct Color c, uint32_t d, int blend, int write, bool opaque) {
	uint32_t const r = d >> 16 & 255, g = d >> 8 & 255, b = d & 255, a = opaque ? 255 : d >> 24, rest = 255 - c.a;
	if (blend == BLEND_ALPHA) {
		c = (struct Color) { over255(c.r * c.a + r * rest), over255(c.g * c.a + g * rest), over255(c.b * c.a + b * rest), over255(c.a * c.a + a * rest) };
	} else if (blend == BLEND_ADD) {
		c = (struct Color) { least(over255(c.r * c.a) + r), least(over255(c.g * c.a) + g), least(over255(c.b * c.a) + b), least(over255(c.a * c.a) + a) };
	} else if (blend == BLEND_MODULATE) {
		c = (struct Color) { over255(c.r * r), over255(c.g * g), over255(c.b * b), over255(c.a * a) };
	} else if (blend == BLEND_MODULATE2) {
		c = (struct Color) { least(over255(c.r * r) * 2), least(over255(c.g * g) * 2), least(over255(c.b * b) * 2), least(over255(c.a * a) * 2) };
	} else if (blend == BLEND_TAKEN) {
		c = (struct Color) { r > c.r ? r - c.r : 0, g > c.g ? g - c.g : 0, b > c.b ? b - c.b : 0, a };
	}
	uint32_t const color = write & WRITE_COLOR ? c.r << 16 | c.g << 8 | c.b : d & 0xFFFFFF;
	return color | (opaque ? 255u : write & WRITE_ALPHA ? c.a : a) << 24;
}

// The same for all three at once, two of them to a number
INLINE uint32_t foggedDot(uint32_t color, uint32_t clear, uint32_t fog) {
	uint32_t const rest = 255 - clear;
	uint32_t two = (color & 0xFF00FF) * clear + (fog & 0xFF00FF) * rest + 0x800080, one = (color >> 8 & 255) * clear + (fog >> 8 & 255) * rest + 128;
	two = (two + (two >> 8 & 0xFF00FF)) >> 8 & 0xFF00FF;
	return two | ((one + (one >> 8)) & 0xFF00);
}

INLINE struct Color fogged(struct Color c, uint32_t clear, uint32_t fog) {
	uint32_t const rest = 255 - clear;
	c.r = over255(c.r * clear + (fog >> 16 & 255) * rest);
	c.g = over255(c.g * clear + (fog >> 8 & 255) * rest);
	c.b = over255(c.b * clear + (fog & 255) * rest);
	return c;
}

// --- Triangles

struct Raster {
	uint32_t* pixels;
	int32_t* depth;
	int64_t stride, x0, y0, x1, y1;
	int units, blend, write;
	bool fog, opaque;
	uint32_t fogColor, threshold;
	float offsetFactor, offsetUnits;
	int64_t drawn;              // dots, for the time they take
	bool unseen;                // only they are counted: nobody's looking
	struct Texture t[UNITS];
};

// How something changes over a triangle: what it is at a place, and with each dot across and down
struct Plane { float at, x, y; };

struct Span { float x, y; float w; struct Plane iw; struct Plane v[V_ALL]; int first, last; };

INLINE float on(const struct Plane* p, float x, float y) { return p->at + p->x * x + p->y * y; }

// Pictures most games in 3D have: repeated, the nearest dot taken. PLAIN leaves the color as the picture's, TINTED multiplies.
// The FOG ones do the same in fog, and hide what's behind; theirs may end at an edge instead of repeating.
enum Kind { KIND_ANY, KIND_PLAIN, KIND_TINTED, KIND_FOG_PLAIN, KIND_FOG_TINTED };

// What those are made of
enum From { FROM_PALETTE, FROM_RGB, FROM_RGBA };

// A row's dots from x to end. The switches are constants where it's called, so each kind has its own loop.
INLINE void row(struct Raster* r, const struct Span* s, const struct Plane* z, int64_t x, int64_t end, int64_t y, int units, bool shaded, bool simple,
	enum Kind kind, enum From source) {
	// (Copies, as what's drawn could be anywhere for all the compiler knows)
	struct Texture pictures[UNITS];
	for (int u = 0; u < units; u++) {
		pictures[u] = r->t[u];
	}
	const uint8_t* const dots = kind ? r->t[0].data : NULL;
	const uint32_t* const colors = kind ? r->t[0].palette : NULL;
	uint32_t const maskX = kind ? (uint32_t) r->t[0].width - 1 : 0, maskY = kind ? (uint32_t) r->t[0].height - 1 : 0, wide = maskX + 1;
	int const format = kind ? r->t[0].format : 0;
	uint32_t const threshold = r->threshold;
	uint32_t* const to = r->pixels + y * r->stride;
	int32_t* const depth = r->depth && r->write & (WRITE_TEST | WRITE_DEPTH) ? r->depth + y * r->stride : NULL;
	bool const test = r->write & WRITE_TEST, keep = r->write & WRITE_DEPTH;
	bool const fog = kind >= KIND_FOG_PLAIN;
	int const first = shaded ? V_RED : fog ? V_FOG : V_COORDS, last = V_COORDS + units * 2;
	struct Color const flat = { (uint32_t) s->v[V_RED].at, (uint32_t) s->v[V_GREEN].at, (uint32_t) s->v[V_BLUE].at, (uint32_t) s->v[V_ALPHA].at };
	while (x < end) {
		int const n = end - x < RUN ? (int) (end - x) : RUN;
		// Exact at the run's first and last dots
		float const px = (float) x + 0.5f - s->x, py = (float) y + 0.5f - s->y, qx = px + (float) (n - 1);
		float const step = n > 1 ? 1 / (float) (n - 1) : 0;
		float const w0 = 1 / on(&s->iw, px, py), w1 = 1 / on(&s->iw, qx, py);
		int32_t v[V_ALL], d[V_ALL];
		for (int i = first; i < last; i++) {
			float a = on(&s->v[i], px, py) * w0, b = on(&s->v[i], qx, py) * w1;
			if (i < V_COORDS) {
				a = limited(a, 0, 255) * 65536 + 32768;
				b = limited(b, 0, 255) * 65536 + 32768;
			} else {
				// (Whole turns of a texture that repeats are left out, so it's in range)
				const struct Texture* const t = &r->t[(i - V_COORDS) >> 1];
				int const size = (i - V_COORDS) & 1 ? t->height : t->width;
				bool const repeat = (i - V_COORDS) & 1 ? t->repeatT : t->repeatS;
				if (repeat && (a > 1024 || a < -1024)) {
					float const turns = floorf(limited(a / (float) size, -1e9f, 1e9f)) * (float) size;
					a -= turns;
					b -= turns;
				}
				a = limited(a, -100000, 100000) * (1 << COORD_BITS);
				b = limited(b, -100000, 100000) * (1 << COORD_BITS);
			}
			v[i] = (int32_t) a;
			d[i] = (int32_t) ((b - a) * step);
		}
		if (units) {   // (toward the lower dot for what's below 0 too)
			for (int i = V_COORDS; i < last; i++) {
				v[i] -= v[i] < 0;
			}
		}
		float const z0 = limited(on(z, px, py), 0, DEEPEST), z1 = limited(on(z, qx, py), 0, DEEPEST);
		int32_t const zAt = (int32_t) z0, zStep = (int32_t) ((z1 - z0) * step * 16);
		int32_t zPart = 0;
		for (int i = 0; i < n; i++, x++) {
			int32_t const deep = zAt + (zPart >> 4);
			zPart += zStep;
			if (depth && test && deep > depth[x]) {
				goto next;
			}
			struct Color c = flat;
			if (shaded) {
				c = (struct Color) { (uint32_t) v[V_RED] >> 16, (uint32_t) v[V_GREEN] >> 16, (uint32_t) v[V_BLUE] >> 16, (uint32_t) v[V_ALPHA] >> 16 };
			}
			if (kind) {
				size_t const at = fog ? (size_t) wrapped(v[V_COORDS + 1] >> COORD_BITS, (int) maskY + 1, pictures[0].repeatT) * (size_t) wide +
					(size_t) wrapped(v[V_COORDS] >> COORD_BITS, (int) wide, pictures[0].repeatS) :
					((uint32_t) (v[V_COORDS + 1] >> COORD_BITS) & maskY) * (size_t) wide + ((uint32_t) (v[V_COORDS] >> COORD_BITS) & maskX);
				uint32_t const from = source == FROM_PALETTE ? colors[dots[at]] : colorAt(dots, NULL, source == FROM_RGB ? FORMAT_RGB : FORMAT_RGBA, at);
				c = textured(c, from, kind == KIND_PLAIN || kind == KIND_FOG_PLAIN ? FUNC_REPLACE : FUNC_MODULATE, source == FROM_PALETTE ? format : source == FROM_RGB ? FORMAT_RGB : FORMAT_RGBA, 0);
			}
			for (int u = 0; u < units && !kind; u++) {
				const struct Texture* const t = &pictures[u];
				c = textured(c, sample(t, v[V_COORDS + u * 2], v[V_COORDS + 1 + u * 2], t->smooth), t->func, t->format, t->color);
			}
			if (c.a < threshold) {
				goto next;
			}
			if (fog) {
				to[x] = 0xFF000000 | foggedDot(c.r << 16 | c.g << 8 | c.b, (uint32_t) v[V_FOG] >> 16, r->fogColor);
			} else if (kind && !simple) {   // (then it's see-through by its alpha, on the screen)
				if (c.a == 255) {
					to[x] = 0xFF000000 | c.r << 16 | c.g << 8 | c.b;
				} else if (c.a) {
					to[x] = blended(c, to[x], BLEND_ALPHA, WRITE_COLOR | WRITE_ALPHA, true);
				}
			} else if (!simple) {
				if (r->fog) {
					c = fogged(c, (uint32_t) v[V_FOG] >> 16, r->fogColor);
				}
				if (r->write & (WRITE_COLOR | WRITE_ALPHA)) {
					to[x] = blended(c, to[x], r->blend, r->write, r->opaque);
				}
			} else {
				to[x] = 0xFF000000 | c.r << 16 | c.g << 8 | c.b;
			}
			if (depth && keep) {
				depth[x] = deep;
			}
next:
			for (int k = first; k < last; k++) {
				v[k] += d[k];
			}
		}
	}
}

struct Corner { int32_t x, y; float z, iw; const float* color; const float* v; };

static struct Plane plane(float a, float b, float c, const float* k) {
	float const p = b - a, q = c - a;
	return (struct Plane) { a, p * k[0] + q * k[1], p * k[2] + q * k[3] };
}

static int64_t ceilingOf(int64_t a, int64_t b) { return a >= 0 ? (a + b - 1) / b : -(-a / b); }   // a / b, for b over 0
static int64_t floorOf(int64_t a, int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

// Corners the way round that has their area over 0. flat: every corner has the first one's color.
static void triangle(struct Raster* r, const struct Corner* a, const struct Corner* b, const struct Corner* c, int64_t area) {
	const struct Corner* const corners[3] = { a, b, c };
	int32_t top = a->y < b->y ? a->y : b->y, bottom = a->y > b->y ? a->y : b->y;
	top = c->y < top ? c->y : top;
	bottom = c->y > bottom ? c->y : bottom;
	int64_t y = (top + ONE / 2 - 1) >> SUB, end = ((bottom - ONE / 2) >> SUB) + 1;
	y = y > r->y0 ? y : r->y0;
	end = end < r->y1 ? end : r->y1;
	if (y >= end) {
		return;
	}
	// A dot is in when its middle is on the right side of all three edges, or on one that's at the top or the left
	struct { int64_t x, y, at; } edges[3];
	for (int i = 0; i < 3; i++) {
		const struct Corner* const p = corners[i];
		const struct Corner* const q = corners[(i + 1) % 3];
		int64_t const dx = q->x - p->x, dy = q->y - p->y;
		edges[i].x = -dy * ONE;
		edges[i].y = dx * ONE;
		edges[i].at = dx * (ONE / 2 - p->y) - dy * (ONE / 2 - p->x) - (dy < 0 || (dy == 0 && dx > 0) ? 0 : 1);
	}
	float const by = (float) ONE / (float) area;
	float const k[4] = { (float) (c->y - a->y) * by, (float) (a->y - b->y) * by, (float) (a->x - c->x) * by, (float) (b->x - a->x) * by };
	struct Span s = { .x = (float) a->x / ONE, .y = (float) a->y / ONE };
	s.iw = plane(a->iw, b->iw, c->iw, k);
	struct Plane z = plane(a->z, b->z, c->z, k);
	if (r->offsetFactor != 0 || r->offsetUnits != 0) {
		float const across = fabsf(z.x), down = fabsf(z.y);
		z.at += (across > down ? across : down) * r->offsetFactor + r->offsetUnits;
	}
	bool const simple = !r->fog && r->opaque && r->blend == BLEND_REPLACE && r->write & WRITE_COLOR;
	bool same = simple;         // one color all over
	for (int i = 0; i < 4; i++) {
		same = same && a->color[i] == b->color[i] && a->color[i] == c->color[i];
		s.v[i] = plane(a->color[i] * a->iw, b->color[i] * b->iw, c->color[i] * c->iw, k);
	}
	if (same) {
		for (int i = 0; i < 4; i++) {
			s.v[i].at = a->color[i] + 0.5f;
		}
	}
	for (int i = V_FOG; i < V_COORDS + r->units * 2; i++) {
		s.v[i] = plane(a->v[i] * a->iw, b->v[i] * b->iw, c->v[i] * c->iw, k);
	}
	enum Kind kind = KIND_ANY;
	enum From source = FROM_PALETTE;
	bool const clear = !r->fog && r->opaque && r->blend == BLEND_ALPHA && (r->write & (WRITE_COLOR | WRITE_ALPHA)) == (WRITE_COLOR | WRITE_ALPHA);
	if ((simple || clear) && r->units == 1) {
		const struct Texture* const t = &r->t[0];
		if (t->repeatS && t->repeatT && !t->smooth && t->format >= FORMAT_RGB && (t->func == FUNC_MODULATE || t->func == FUNC_REPLACE)) {
			// (White times a color is that color)
			bool white = true;
			for (int i = 0; i < 4; i++) {
				white = white && a->color[i] >= 255 && b->color[i] >= 255 && c->color[i] >= 255;
			}
			kind = white ? KIND_PLAIN : t->func == FUNC_MODULATE ? KIND_TINTED : KIND_ANY;
			source = t->palette ? FROM_PALETTE : t->format == FORMAT_RGB ? FROM_RGB : FROM_RGBA;
			if (white) {
				for (int i = 0; i < 4; i++) {
					s.v[i].at = 255;
				}
			}
		}
	}
	if (r->fog && r->opaque && r->blend == BLEND_REPLACE && r->write & WRITE_COLOR && r->units == 1) {
		const struct Texture* const t = &r->t[0];
		if (!t->smooth && t->format >= FORMAT_RGB && (t->func == FUNC_MODULATE || t->func == FUNC_REPLACE)) {
			bool white = true;
			same = true;
			for (int i = 0; i < 4; i++) {
				white = white && a->color[i] >= 255 && b->color[i] >= 255 && c->color[i] >= 255;
				same = same && a->color[i] == b->color[i] && a->color[i] == c->color[i];
			}
			// (What replaces the color keeps its alpha when it has none of its own)
			kind = white ? KIND_FOG_PLAIN : t->func == FUNC_MODULATE ? KIND_FOG_TINTED : KIND_ANY;
			source = t->palette ? FROM_PALETTE : t->format == FORMAT_RGB ? FROM_RGB : FROM_RGBA;
			for (int i = 0; i < 4 && same && kind != KIND_ANY; i++) {
				s.v[i].at = limited(a->color[i], 0, 255) + 0.5f;
			}
		}
	}
	#define ROW(shaded, simple, kind) (source == FROM_PALETTE ? row(r, &s, &z, from, to + 1, y, 1, shaded, simple, kind, FROM_PALETTE) \
		: source == FROM_RGB ? row(r, &s, &z, from, to + 1, y, 1, shaded, simple, kind, FROM_RGB) : row(r, &s, &z, from, to + 1, y, 1, shaded, simple, kind, FROM_RGBA))
	for (; y < end; y++) {
		int64_t from = r->x0, to = r->x1 - 1;
		for (int i = 0; i < 3; i++) {
			int64_t const rest = edges[i].at + edges[i].y * y;
			if (edges[i].x > 0) {
				int64_t const x = ceilingOf(-rest, edges[i].x);
				from = x > from ? x : from;
			} else if (edges[i].x < 0) {
				int64_t const x = floorOf(rest, -edges[i].x);
				to = x < to ? x : to;
			} else if (rest < 0) {
				to = -1;
			}
		}
		if (from > to) {
			continue;
		}
		r->drawn += to + 1 - from;
		if (r->unseen) {
			continue;
		}
		if (kind == KIND_FOG_PLAIN) {
			ROW(false, false, KIND_FOG_PLAIN);
		} else if (kind == KIND_FOG_TINTED) {
			if (same) {
				ROW(false, false, KIND_FOG_TINTED);
			} else {
				ROW(true, false, KIND_FOG_TINTED);
			}
		} else if (kind == KIND_PLAIN) {
			if (simple) {
				ROW(false, true, KIND_PLAIN);
			} else {
				ROW(false, false, KIND_PLAIN);
			}
		} else if (kind == KIND_TINTED) {
			if (same) {
				ROW(false, true, KIND_TINTED);
			} else if (simple) {
				ROW(true, true, KIND_TINTED);
			} else {
				ROW(true, false, KIND_TINTED);
			}
		} else if (simple && r->units == 1) {
			if (same) {
				row(r, &s, &z, from, to + 1, y, 1, false, true, KIND_ANY, FROM_PALETTE);
			} else {
				row(r, &s, &z, from, to + 1, y, 1, true, true, KIND_ANY, FROM_PALETTE);
			}
		} else if (simple && !r->units) {
			if (same) {
				row(r, &s, &z, from, to + 1, y, 0, false, true, KIND_ANY, FROM_PALETTE);
			} else {
				row(r, &s, &z, from, to + 1, y, 0, true, true, KIND_ANY, FROM_PALETTE);
			}
		} else if (r->units == 1) {
			row(r, &s, &z, from, to + 1, y, 1, true, false, KIND_ANY, FROM_PALETTE);
		} else if (!r->units) {
			row(r, &s, &z, from, to + 1, y, 0, true, false, KIND_ANY, FROM_PALETTE);
		} else {
			row(r, &s, &z, from, to + 1, y, r->units, true, false, KIND_ANY, FROM_PALETTE);
		}
	}
}

#undef ROW

struct View { float x, y, width, height, near, far; };

enum { MOST_CORNERS = 12 };

// The part of a polygon on one side of a plane
static int cut(struct Vertex* p, int n, int side, float guard) {
	struct Vertex out[MOST_CORNERS];
	int m = 0;
	#define FROM(v) (side == 0 ? (v)->w + (v)->z : side == 1 ? (v)->w - (v)->z : side == 2 ? (v)->w * guard + (v)->x : side == 3 ? (v)->w * guard - (v)->x \
		: side == 4 ? (v)->w * guard + (v)->y : (v)->w * guard - (v)->y)
	for (int i = 0; i < n; i++) {
		const struct Vertex* const a = &p[i];
		const struct Vertex* const b = &p[(i + 1) % n];
		float const da = FROM(a), db = FROM(b);
		if (da >= 0 && m < MOST_CORNERS) {
			out[m++] = *a;
		}
		if ((da >= 0) != (db >= 0) && m < MOST_CORNERS) {
			// (From the one inside, so an edge two triangles share is cut in the same place for both)
			const struct Vertex* const in = da >= 0 ? a : b;
			const struct Vertex* const away = da >= 0 ? b : a;
			float const di = da >= 0 ? da : db, dw = da >= 0 ? db : da, t = di / (di - dw);
			struct Vertex* const o = &out[m++];
			o->x = in->x + (away->x - in->x) * t;
			o->y = in->y + (away->y - in->y) * t;
			o->z = in->z + (away->z - in->z) * t;
			o->w = in->w + (away->w - in->w) * t;
			for (int j = 0; j < V_ALL; j++) {
				o->v[j] = in->v[j] + (away->v[j] - in->v[j]) * t;
			}
			for (int j = 0; j < 4; j++) {
				o->back[j] = in->back[j] + (away->back[j] - in->back[j]) * t;
			}
			o->out = 0;
		}
	}
	#undef FROM
	memcpy(p, out, (size_t) m * sizeof(*p));
	return m;
}

static bool corner(const struct Vertex* v, const struct View* view, struct Corner* to) {
	if (!(v->w > 1e-20f)) {
		return false;
	}
	float const iw = 1 / v->w;
	to->x = whole((view->x + (v->x * iw + 1) * 0.5f * view->width) * ONE, 1 << 20);
	to->y = whole((view->y + (1 - v->y * iw) * 0.5f * view->height) * ONE, 1 << 20);
	to->z = (view->near + (view->far - view->near) * 0.5f * (v->z * iw + 1)) * DEEPEST;
	to->iw = iw;
	to->color = v->v;
	to->v = v->v;
	return true;
}

static void polygon(const struct Call* c, struct Raster* r, const struct View* view, const struct Corner* corners, const struct Vertex* const* from, int n,
	const struct Vertex* flat) {
	for (int i = 1; i + 1 < n; i++) {
		struct Corner k[3] = { corners[0], corners[i], corners[i + 1] };
		int64_t const area = (int64_t) (k[1].x - k[0].x) * (k[2].y - k[0].y) - (int64_t) (k[2].x - k[0].x) * (k[1].y - k[0].y);
		if (!area) {
			continue;
		}
		// (Down the screen is up in the view, so its area is under 0 when it goes against the clock)
		bool const front = (area < 0) != (c->i[CLOCKWISE] != 0);
		if (c->i[CULL] == (front ? 2 : 1)) {
			continue;
		}
		bool const back = !front && c->i[LIT] && c->i[TWO_SIDED];
		const struct Vertex* const at[3] = { from[0], from[i], from[i + 1] };
		for (int j = 0; j < 3; j++) {
			const struct Vertex* const v = flat ? flat : at[j];
			k[j].color = back ? v->back : v->v;
		}
		if (area > 0) {
			triangle(r, &k[0], &k[1], &k[2], area);
		} else {
			triangle(r, &k[0], &k[2], &k[1], -area);
		}
	}
}

NATIVE(renderDraw) {
	struct Call c;
	if (!begin(vm, args, true, &c)) {
		vm->s->left -= 16;
		return NATIVE_OK;
	}
	uint32_t indexCount, stripCount;
	const int32_t* const indices = array(vm, objectAt(&c, INDICES), T_INT, &indexCount);
	const int32_t* const lengths = array(vm, objectAt(&c, LENGTHS), T_INT, &stripCount);
	int64_t const count = c.i[VERTICES];
	struct View const view = { (float) c.i[VIEW], (float) c.i[VIEW + 1], (float) c.i[VIEW + 2], (float) c.i[VIEW + 3], c.f[RANGE], c.f[RANGE + 1] };
	if (!indices || !lengths || count < 1 || count > 65535 || view.width < 1 || view.height < 1 || view.width > MOST_SIDE || view.height > MOST_SIDE) {
		return bad(vm);
	}
	struct Raster r = { .pixels = c.pixels, .depth = c.depth, .stride = c.stride, .x0 = c.x0, .y0 = c.y0, .x1 = c.x1, .y1 = c.y1, .blend = c.i[BLEND],
		.write = c.i[WRITE], .fog = c.i[FOG], .opaque = c.i[OPAQUE], .fogColor = (uint32_t) c.i[FOG_COLOR], .offsetFactor = limited(c.f[OFFSET], -1e6f, 1e6f),
		.offsetUnits = limited(c.f[OFFSET + 1], -1e8f, 1e8f),
		.unseen = phoneOf(vm)->drawn && phoneOf(vm)->mute && !phoneOf(vm)->drawn->watched };
	float const threshold = limited(c.f[THRESHOLD], 0, 1) * 255;
	r.threshold = (uint32_t) threshold + ((float) (uint32_t) threshold < threshold);
	// (A second texture with no first is the first)
	struct { int32_t from; } used[UNITS];
	int units = 0;
	int32_t moved[INTS];
	float movedFloats[FLOATS];
	for (int u = 0; u < UNITS; u++) {
		if (c.i[TEXTURE + u * TEXTURE_SIZE] && texture(&c, u, &r.t[units])) {
			const struct Texture* const t = &r.t[units];
			if ((t->width & (t->width - 1)) || (t->height & (t->height - 1))) {
				return bad(vm);
			}
			used[units++].from = u;
		}
	}
	Ref swapped = 0;
	if (units == 1 && used[0].from == 1) {
		memcpy(moved, c.i, sizeof(moved));
		memcpy(moved + TEXTURE, c.i + TEXTURE + TEXTURE_SIZE, TEXTURE_SIZE * sizeof(*moved));
		memcpy(movedFloats, c.f, sizeof(movedFloats));
		memcpy(movedFloats + COORD_SCALE, c.f + COORD_SCALE + COORD_SIZE, COORD_SIZE * sizeof(*movedFloats));
		c.i = moved;
		c.f = movedFloats;
		swapped = objectAt(&c, COORDS);
		put32(vm, c.objects + ARRAY_HEADER + 4 * COORDS, objectAt(&c, COORDS + 1));
	}
	r.units = units;
	// How far past the sides of the view a corner may be before it's cut off there
	float const side = view.width > view.height ? view.width : view.height, guard = side > 4096 ? 1 : 8192 / side;
	struct Vertex* const all = vertices(&c, count, units, guard);
	if (swapped) {
		put32(vm, c.objects + ARRAY_HEADER + 4 * COORDS, swapped);
	}
	if (!all) {
		return NATIVE_THROW;
	}
	int64_t triangles = 0;
	uint64_t at = 0;
	for (uint32_t s = 0; s < stripCount; s++) {
		int64_t const length = lengths[s];
		if (length < 3 || (uint64_t) length > indexCount - at) {
			break;
		}
		for (int64_t i = 0; i + 2 < length; i++) {
			// Every second one is the other way round
			uint32_t const a = (uint32_t) indices[at + (uint64_t) (i + (i & 1))], b = (uint32_t) indices[at + (uint64_t) (i + 1 - (i & 1))],
				last = (uint32_t) indices[at + (uint64_t) (i + 2)];
			triangles++;
			if (a >= count || b >= count || last >= count || a == b || b == last || a == last) {
				continue;
			}
			const struct Vertex* const v[3] = { &all[a], &all[b], &all[last] };
			if (v[0]->out & v[1]->out & v[2]->out & 63) {
				continue;
			}
			uint32_t const crossed = v[0]->out | v[1]->out | v[2]->out;
			const struct Vertex* const flat = c.i[FLAT] ? v[2] : NULL;
			struct Corner corners[MOST_CORNERS];
			if (!(crossed & ~15u)) {
				if (corner(v[0], &view, &corners[0]) && corner(v[1], &view, &corners[1]) && corner(v[2], &view, &corners[2])) {
					polygon(&c, &r, &view, corners, v, 3, flat);
				}
				continue;
			}
			struct Vertex part[MOST_CORNERS];
			const struct Vertex* from[MOST_CORNERS];
			for (int j = 0; j < 3; j++) {
				part[j] = *v[j];
			}
			int n = 3;
			for (int k = 0; k < 6 && n >= 3; k++) {
				if (crossed & 16u << k) {
					n = cut(part, n, k, guard);
				}
			}
			bool good = n >= 3;
			for (int j = 0; j < n && good; j++) {
				good = corner(&part[j], &view, &corners[j]);
				from[j] = &part[j];
			}
			if (good) {
				polygon(&c, &r, &view, corners, from, n, flat);
			}
		}
		at += (uint64_t) length;
	}
	free(all);
	int64_t const time = 200 + count * (c.i[LIT] ? 40 : 20) + triangles * 20 + r.drawn * (1 + units) / 2;
	vm->s->left -= (int32_t) (time < 1 << 24 ? time : 1 << 24);
	return NATIVE_OK;
}

// A picture's part into a box on the screen
NATIVE(renderImage) {
	struct Call c;
	struct Texture t;
	if (!begin(vm, args, true, &c) || !texture(&c, 0, &t)) {
		vm->s->left -= 16;
		return NATIVE_OK;
	}
	const float* const p = c.f + PLACE;
	const int32_t* const crop = c.i + CROP;
	float const x = p[0], y = p[1], width = p[2], height = p[3];
	int64_t const wide = llabs((int64_t) crop[2]), high = llabs((int64_t) crop[3]);
	if (!(width > 0) || !(height > 0) || !(width < 1e9f) || !(height < 1e9f) || !(fabsf(x) < 1e9f) || !(fabsf(y) < 1e9f) || !wide || !high || wide > 1 << 16
		|| high > 1 << 16) {
		return NATIVE_OK;
	}
	// The dots whose middles are in it
	int64_t const left = (int64_t) ceilf(x - 0.5f), right = (int64_t) ceilf(x + width - 0.5f);
	int64_t const top = (int64_t) ceilf(y - 0.5f), bottom = (int64_t) ceilf(y + height - 0.5f);
	int64_t const x0 = left > c.x0 ? left : c.x0, x1 = right < c.x1 ? right : c.x1, y0 = top > c.y0 ? top : c.y0, y1 = bottom < c.y1 ? bottom : c.y1;
	int const write = c.i[WRITE], blend = c.i[BLEND];
	int32_t const deep = (int32_t) (limited(p[4], 0, 1) * DEEPEST);
	uint32_t const alpha = (uint32_t) (limited(c.f[ALPHA], 0, 1) * 255 + 0.5f);
	float const threshold = limited(c.f[THRESHOLD], 0, 1) * 255;
	uint32_t const lowest = (uint32_t) threshold + ((float) (uint32_t) threshold < threshold);
	uint32_t clear = 255;
	if (c.i[FOG]) {
		const float* const g = c.f + FOG_RANGE;
		float const away = p[5];
		float const v = c.i[FOG] == FOG_EXPONENTIAL ? exponential(-(double) g[2] * (away > 0 ? away : 0)) : g[1] != g[0] ? (g[1] - away) / (g[1] - g[0]) : away < g[1];
		clear = (uint32_t) (limited(v, 0, 1) * 255 + 0.5f);
	}
	bool const repeatS = c.i[TEXTURE + 3], opaque = c.i[OPAQUE];
	bool const over = opaque && blend == BLEND_REPLACE && write & WRITE_COLOR;
	float const across = (float) wide / width, down = (float) high / height;
	for (int64_t row = y0; row < y1; row++) {
		int64_t v = (int64_t) (((float) row + 0.5f - y) * down);
		v = v < 0 ? 0 : v >= high ? high - 1 : v;
		v = crop[1] + (crop[3] < 0 ? high - 1 - v : v);
		if (c.i[TEXTURE + 4]) {
			v = (v % t.height + t.height) % t.height;
		} else if (v < 0 || v >= t.height) {
			continue;
		}
		uint32_t* const to = c.pixels + row * c.stride;
		int32_t* const depth = c.depth ? c.depth + row * c.stride : NULL;
		for (int64_t i = x0; i < x1; i++) {
			if (depth && write & WRITE_TEST && deep > depth[i]) {
				continue;
			}
			int64_t u = (int64_t) (((float) i + 0.5f - x) * across);
			u = u < 0 ? 0 : u >= wide ? wide - 1 : u;
			u = crop[0] + (crop[2] < 0 ? wide - 1 - u : u);
			if (u < 0 || u >= t.width) {
				if (!repeatS) {
					continue;
				}
				u = (u % t.width + t.width) % t.width;
			}
			uint32_t const s = colorAt(t.data, t.palette, t.format, (size_t) (v * t.width + u));
			struct Color color = { s >> 16 & 255, s >> 8 & 255, s & 255, over255((s >> 24) * alpha) };
			if (color.a < lowest) {
				continue;
			}
			if (clear != 255) {
				color = fogged(color, clear, (uint32_t) c.i[FOG_COLOR]);
			}
			to[i] = over ? 0xFF000000 | color.r << 16 | color.g << 8 | color.b : blended(color, to[i], blend, write, opaque);
			if (depth && write & WRITE_DEPTH) {
				depth[i] = deep;
			}
		}
	}
	int64_t const dots = x1 > x0 && y1 > y0 ? (x1 - x0) * (y1 - y0) : 0;
	vm->s->left -= 100 + (int32_t) (dots >> 1);
	return NATIVE_OK;
}

NATIVE(renderClear) {
	struct Call c;
	if (begin(vm, args, false, &c)) {
		uint32_t const color = (uint32_t) c.i[COLOR] | (c.i[OPAQUE] ? 0xFF000000 : 0);
		for (int64_t y = c.y0; y < c.y1; y++) {
			for (int64_t x = c.x0; x < c.x1 && c.i[WRITE] & WRITE_COLOR; x++) {
				c.pixels[y * c.stride + x] = color;
			}
			for (int64_t x = c.x0; x < c.x1 && c.depth && c.i[WRITE] & WRITE_DEPTH; x++) {
				c.depth[y * c.stride + x] = DEEPEST;
			}
		}
		payDrawing(vm, (c.x1 - c.x0) * (c.y1 - c.y0));
		uint32_t pixels;
		if (arrayData(vm, objectAt(&c, PIXELS), &pixels) && c.stride == phoneOf(vm)->width && pixels == (uint32_t) (c.stride * phoneOf(vm)->height)) {
			noteView(phoneOf(vm), c.x0, c.y0, c.x1, c.y1);
		}
	}
	return NATIVE_OK;
}

// --- Matrices and turns

NATIVE(renderMultiply) {
	float* const out = floats(vm, REF(0), 16);
	const float* const a = floats(vm, REF(1), 16);
	const float* const b = floats(vm, REF(2), 16);
	if (!out || !a || !b) {
		return throwNew(vm, "java/lang/NullPointerException", NULL);
	}
	product(out, a, b);
	vm->s->left -= 60;
	return NATIVE_OK;
}

NATIVE(renderInvert) {
	float* const out = floats(vm, REF(0), 16);
	const float* const m = floats(vm, REF(1), 16);
	if (!out || !m) {
		return throwNew(vm, "java/lang/NullPointerException", NULL);
	}
	args[0] = inverse(out, m);
	vm->s->left -= 150;
	return NATIVE_OK;
}

NATIVE(renderCompose) {
	float* const out = floats(vm, REF(0), 16);
	const float* const p = floats(vm, REF(1), 10);
	const float* const m = floats(vm, REF(2), 16);
	if (!out || !p) {
		return throwNew(vm, "java/lang/NullPointerException", NULL);
	}
	float const x = p[6], y = p[7], z = p[8], w = p[9];
	float const t[16] = {
		(1 - 2 * (y * y + z * z)) * p[3], 2 * (x * y - z * w) * p[4], 2 * (x * z + y * w) * p[5], p[0],
		2 * (x * y + z * w) * p[3], (1 - 2 * (x * x + z * z)) * p[4], 2 * (y * z - x * w) * p[5], p[1],
		2 * (x * z - y * w) * p[3], 2 * (y * z + x * w) * p[4], (1 - 2 * (x * x + y * y)) * p[5], p[2],
		0, 0, 0, 1,
	};
	if (m) {
		product(out, t, m);
	} else {
		memcpy(out, t, sizeof(t));
	}
	vm->s->left -= 60;
	return NATIVE_OK;
}

NATIVE(renderTransform) {
	const float* const m = floats(vm, REF(0), 16);
	uint32_t length;
	float* const v = array(vm, REF(1), T_FLOAT, &length);
	if (!m || !v) {
		return throwNew(vm, "java/lang/NullPointerException", NULL);
	}
	for (uint32_t i = 0; i + 3 < length; i += 4) {
		float const x = v[i], y = v[i + 1], z = v[i + 2], w = v[i + 3];
		for (uint32_t j = 0; j < 4; j++) {
			v[i + j] = m[j * 4] * x + m[j * 4 + 1] * y + m[j * 4 + 2] * z + m[j * 4 + 3] * w;
		}
	}
	vm->s->left -= 20 + (int32_t) (length * 2);
	return NATIVE_OK;
}

static double arctangent(double y, double x) {
	static const double pi = 3.14159265358979323846;
	double const a = fabs(x), b = fabs(y);
	if (!(a + b > 0)) {
		return 0;
	}
	// Halved three times, then its series
	double t = a > b ? b / a : a / b;
	for (int i = 0; i < 3; i++) {
		t = t / (1 + sqrt(1 + t * t));
	}
	double const z = t * t;
	double v = 8 * t * (1 - z * (1.0 / 3 - z * (1.0 / 5 - z * (1.0 / 7 - z * (1.0 / 9 - z * (1.0 / 11 - z / 13))))));
	v = a > b ? v : pi / 2 - v;
	v = x < 0 ? pi - v : v;
	return y < 0 ? -v : v;
}

NATIVE(renderAtan2) {
	setSlotDouble(args, arctangent(slotDouble(args), slotDouble(args + 2)));
	vm->s->left -= 40;
	return NATIVE_OK;
}

static void slerp(float* out, const float* a, const float* b, float s) {
	double cosine = 0, across = 0;
	for (int i = 0; i < 4; i++) {
		cosine += (double) a[i] * b[i];
	}
	double const rest = 1 - cosine * cosine;
	across = rest > 0 ? sqrt(rest) : 0;
	double p = 1 - s, q = s;
	if (across > 1e-4) {
		double const angle = arctangent(across, cosine);
		p = mathSin((1 - s) * angle) / across;
		q = mathSin(s * angle) / across;
	}
	float v[4];
	for (int i = 0; i < 4; i++) {
		v[i] = (float) (p * a[i] + q * b[i]);
	}
	memcpy(out, v, sizeof(v));
}

static void turnBy(float* out, const float* a, const float* b) {
	float const v[4] = { a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] + a[1] * b[3] + a[2] * b[0] - a[0] * b[2],
		a[3] * b[2] + a[2] * b[3] + a[0] * b[1] - a[1] * b[0], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2] };
	memcpy(out, v, sizeof(v));
}

// The logarithm of the turn from a to b, and the turn it's the logarithm of
static void logarithm(float* out, const float* a, const float* b) {
	float d[4];
	turnBy(d, (float[4]) { -a[0], -a[1], -a[2], a[3] }, b);
	double const size = sqrt((double) d[0] * d[0] + (double) d[1] * d[1] + (double) d[2] * d[2]);
	double const by = size > 1e-9 ? arctangent(size, d[3]) / size : 1;
	for (int i = 0; i < 3; i++) {
		out[i] = (float) (d[i] * by);
	}
}

static void turnOf(float* out, const float* l) {
	double const size = sqrt((double) l[0] * l[0] + (double) l[1] * l[1] + (double) l[2] * l[2]);
	double const by = size > 1e-9 ? mathSin(size) / size : 1;
	for (int i = 0; i < 3; i++) {
		out[i] = (float) (l[i] * by);
	}
	out[3] = (float) mathCos(size);
}

// (out, v, a, b, s)
NATIVE(renderSlerp) {
	float* const out = floats(vm, REF(0), 4);
	uint32_t length;
	const float* const v = array(vm, REF(1), T_FLOAT, &length);
	if (!out || !v || args[2] < 0 || args[3] < 0 || (int64_t) args[2] + 4 > length || (int64_t) args[3] + 4 > length) {
		return bad(vm);
	}
	slerp(out, v + args[2], v + args[3], slotFloat(args[4]));
	vm->s->left -= 200;
	return NATIVE_OK;
}

// (out, v, before, a, b, after, s, scaleA, scaleB)
NATIVE(renderSquad) {
	float* const out = floats(vm, REF(0), 4);
	uint32_t length;
	const float* const v = array(vm, REF(1), T_FLOAT, &length);
	for (int i = 2; i < 6; i++) {
		if (!out || !v || args[i] < 0 || (int64_t) args[i] + 4 > length) {
			return bad(vm);
		}
	}
	const float* const a = v + args[3];
	const float* const b = v + args[4];
	float const s = slotFloat(args[6]);
	float before[3], middle[3], after[3], la[3], lb[3], qa[4], qb[4], p[4], q[4];
	logarithm(before, v + args[2], a);
	logarithm(middle, a, b);
	logarithm(after, b, v + args[5]);
	for (int i = 0; i < 3; i++) {
		la[i] = (slotFloat(args[7]) * (middle[i] + before[i]) / 2 - middle[i]) / 2;
		lb[i] = (middle[i] - slotFloat(args[8]) * (after[i] + middle[i]) / 2) / 2;
	}
	turnOf(qa, la);
	turnOf(qb, lb);
	turnBy(qa, a, qa);
	turnBy(qb, b, qb);
	slerp(p, a, b, s);
	slerp(q, qa, qb, s);
	slerp(out, p, q, 2 * s * (1 - s));
	vm->s->left -= 900;
	return NATIVE_OK;
}

// --- Vertices that move

// (out, from, n, parts, scale, bias, weight, add)
NATIVE(renderMix) {
	uint32_t length, fromLength;
	float* const out = array(vm, REF(0), T_FLOAT, &length);
	const int16_t* const shorts = array(vm, REF(1), T_SHORT, &fromLength);
	const float* const bias = floats(vm, REF(5), 3);
	int32_t const n = args[2], parts = args[3];
	if (!out || !shorts || n < 0 || (uint32_t) n > length || (uint32_t) n > fromLength || parts < 1) {
		return bad(vm);
	}
	float const weight = slotFloat(args[6]), scale = slotFloat(args[4]) * weight;
	for (int32_t i = 0, p = 0; i < n; i++, p = p + 1 == parts ? 0 : p + 1) {
		float const v = shorts[i] * scale + (bias && p < 3 ? bias[p] * weight : 0);
		out[i] = args[7] ? out[i] + v : v;
	}
	vm->s->left -= 20 + n;
	return NATIVE_OK;
}

// (out, outNormals, weights, positions, normals, m, first, count, weight)
NATIVE(renderBone) {
	uint32_t lengths[5];
	float* a[5];
	for (int i = 0; i < 5; i++) {
		a[i] = array(vm, REF(i), T_FLOAT, &lengths[i]);
	}
	const float* const m = floats(vm, REF(5), 16);
	int64_t const first = args[6], end = first + args[7];
	if (!m || !a[0] || !a[2] || !a[3] || first < 0 || args[7] < 0 || end * 3 > lengths[0] || end > lengths[2] || end * 3 > lengths[3]) {
		return bad(vm);
	}
	bool const normals = a[1] && a[4] && end * 3 <= lengths[1] && end * 3 <= lengths[4];
	float const weight = slotFloat(args[8]);
	float turn[9];
	normalMatrix(turn, m);
	// (So that bones of any size count by their weights alone)
	float const size = sqrtf(dot(turn, turn));
	for (int i = 0; i < 9; i++) {
		turn[i] = size > 0 ? turn[i] / size * weight : 0;
	}
	for (int64_t i = first; i < end; i++) {
		const float* const p = a[3] + i * 3;
		float* const to = a[0] + i * 3;
		for (int j = 0; j < 3; j++) {
			to[j] += weight * (m[j * 4] * p[0] + m[j * 4 + 1] * p[1] + m[j * 4 + 2] * p[2] + m[j * 4 + 3]);
		}
		if (normals) {
			const float* const n = a[4] + i * 3;
			for (int j = 0; j < 3; j++) {
				a[1][i * 3 + j] += turn[j * 3] * n[0] + turn[j * 3 + 1] * n[1] + turn[j * 3 + 2] * n[2];
			}
		}
		a[2][i] += weight;
	}
	vm->s->left -= 60 + 12 * args[7];
	return NATIVE_OK;
}

// (out, outNormals, weights, positions, normals)
NATIVE(renderBones) {
	uint32_t lengths[5];
	float* a[5];
	for (int i = 0; i < 5; i++) {
		a[i] = array(vm, REF(i), T_FLOAT, &lengths[i]);
	}
	uint64_t const n = lengths[2];
	if (!a[0] || !a[2] || !a[3] || n * 3 > lengths[0] || n * 3 > lengths[3]) {
		return bad(vm);
	}
	bool const normals = a[1] && a[4] && n * 3 <= lengths[1] && n * 3 <= lengths[4];
	for (size_t i = 0; i < n; i++) {
		if (a[2][i] > 0) {
			float const by = 1 / a[2][i];
			for (size_t j = i * 3; j < i * 3 + 3; j++) {
				a[0][j] *= by;
			}
			continue;
		}
		memcpy(a[0] + i * 3, a[3] + i * 3, 3 * sizeof(float));
		if (normals) {
			memcpy(a[1] + i * 3, a[4] + i * 3, 3 * sizeof(float));
		}
	}
	vm->s->left -= 20 + 4 * (int32_t) n;
	return NATIVE_OK;
}

// --- Mascot Capsule's shapes

enum { SHADE_LIGHT = 12, SHADE_DOT = 21, SHADE_NEAR = 23, SHADES = 24 };

static void placed(const float* m, const float* p, float* to) {
	for (int j = 0; j < 3; j++) {
		to[j] = m[j * 4] * p[0] + m[j * 4 + 1] * p[1] + m[j * 4 + 2] * p[2] + m[j * 4 + 3];
	}
}

// (out, colors, sphere, positions, normals, own, which, count, shade)
NATIVE(renderShade) {
	uint32_t vertexCount, have, whichCount;
	int64_t const n = args[7];
	const float* const s = floats(vm, REF(8), SHADES);
	const float* const from = array(vm, REF(3), T_FLOAT, &vertexCount);
	const float* const normals = array(vm, REF(4), T_FLOAT, &have);
	const int32_t* const which = array(vm, REF(6), T_INT, &whichCount);
	vertexCount /= 3;
	if (!s || !from || n < 0 || n > 1 << 24 || (which ? n > whichCount : n > vertexCount) || !normals || have / 3 < vertexCount) {
		return bad(vm);
	}
	float* const out = floats(vm, REF(0), (uint32_t) n * 3);
	float* const colors = REF(1) ? floats(vm, REF(1), (uint32_t) n * 3) : NULL;
	float* const sphere = REF(2) ? floats(vm, REF(2), (uint32_t) n * 2) : NULL;
	const float* const own = REF(5) ? floats(vm, REF(5), (uint32_t) n * 3) : NULL;
	if (!out || (REF(1) && !colors) || (REF(2) && !sphere) || (REF(5) && !own)) {
		return bad(vm);
	}
	const float* const l = s + SHADE_LIGHT;
	for (int64_t i = 0; i < n; i++) {
		int64_t const v = which ? which[i] : i;
		if (v < 0 || v >= vertexCount) {
			return bad(vm);
		}
		placed(s, from + v * 3, out + i * 3);
		if (!colors && !sphere) {
			continue;
		}
		const float* const k = normals + v * 3;
		float turned[3];
		for (int j = 0; j < 3; j++) {
			turned[j] = s[j * 4] * k[0] + s[j * 4 + 1] * k[1] + s[j * 4 + 2] * k[2];
		}
		normalize(turned);
		if (colors) {
			float const facing = -dot(turned, l);
			float bright = limited(l[4] + l[3] * (facing > 0 ? facing : 0), 0, 1);
			bright = l[5] != 0 ? bright >= l[6] ? l[7] : l[8] : bright;
			for (int j = 0; j < 3; j++) {
				colors[i * 3 + j] = own ? own[i * 3 + j] * bright : bright;
			}
		}
		if (sphere) {
			sphere[i * 2] = turned[0] * 0.5f + 0.5f;
			sphere[i * 2 + 1] = turned[1] * 0.5f + 0.5f;
		}
	}
	vm->s->left -= 40 + (int32_t) n * (colors || sphere ? 16 : 8);
	return NATIVE_OK;
}

enum { SHAPE_POINTS = 1, SHAPE_LINES, SHAPE_TRIANGLES, SHAPE_QUADS, SHAPE_SPRITES };

// count numbers from an array, or NULL when it hasn't as many
static const int32_t* some(const struct Vm* vm, Ref ref, int32_t from, int64_t count) {
	uint32_t length;
	const int32_t* const d = array(vm, ref, T_INT, &length);
	return d && from >= 0 && from + count <= length ? d + from : NULL;
}

// (positions, normals, coords, colors, indices, lengths, command, count, from and where for each of the first four, shade)
NATIVE(renderShapes) {
	uint32_t const command = (uint32_t) args[6];
	int const kind = (int) (command >> 24), n = args[7];
	if (kind < SHAPE_POINTS || kind > SHAPE_SPRITES || n < 1 || n > 255) {
		return bad(vm);
	}
	int const given = kind == SHAPE_SPRITES ? 1 : kind, sides = kind == SHAPE_TRIANGLES ? 3 : 4;
	bool const flat = kind != SHAPE_TRIANGLES && kind != SHAPE_QUADS;
	uint32_t const corners = (uint32_t) (n * sides);
	float* const positions = floats(vm, REF(0), corners * 3);
	float* const normals = floats(vm, REF(1), corners * 3);
	float* const coords = floats(vm, REF(2), corners * 2);
	float* const colors = floats(vm, REF(3), corners * 3);
	uint32_t indexCount, lengthCount;
	int32_t* const indices = array(vm, REF(4), T_INT, &indexCount);
	int32_t* const lengths = array(vm, REF(5), T_INT, &lengthCount);
	const float* const s = floats(vm, REF(16), SHADES);
	if (!positions || !normals || !coords || !colors || indexCount < corners || lengthCount < (uint32_t) n || !s) {
		return bad(vm);
	}
	int const normalKind = flat ? 0 : (int) (command >> 8 & 3), colorKind = (int) (command >> 10 & 3), coordKind = (int) (command >> 12 & 3);
	const int32_t* const p = some(vm, REF(8), args[9], n * given * 3);
	const int32_t* const k = normalKind >= 2 ? some(vm, REF(10), args[11], n * (normalKind == 3 ? given : 1) * 3) : NULL;
	bool const mapped = kind == SHAPE_SPRITES ? coordKind != 0 : !flat && coordKind == 3;
	const int32_t* const t = mapped ? some(vm, REF(12), args[13], kind == SHAPE_SPRITES ? (coordKind == 1 ? 8 : n * 8) : n * given * 2) : NULL;
	const int32_t* const c = colorKind ? some(vm, REF(14), args[15], colorKind == 1 ? 1 : n) : NULL;
	if (!p || (normalKind >= 2 && !k) || (mapped && !t) || (colorKind && !c)) {
		return throwNew(vm, "java/lang/IllegalArgumentException", NULL);
	}
	bool const deep = s[SHADE_NEAR] > 0;
	for (int i = 0; i < n; i++) {
		float* const at = positions + i * sides * 3;
		float* const uv = coords + i * sides * 2;
		int const first = i * sides;
		lengths[i] = sides;
		for (int j = 0; j < sides; j++) {
			// (A strip goes across, a face with four corners goes round)
			indices[first + j] = first + (!flat && sides == 4 && j >= 2 ? 5 - j : j);
			uint32_t const rgb = c ? (uint32_t) c[colorKind == 1 ? 0 : i] : 0xFFFFFF;
			for (int q = 0; q < 3; q++) {
				colors[(first + j) * 3 + q] = (float) (rgb >> (16 - q * 8) & 255) / 255;
				normals[(first + j) * 3 + q] = k ? (float) k[(normalKind == 3 ? first + j : i) * 3 + q] : 0;
			}
		}
		if (!flat) {
			for (int j = 0; j < sides * 3; j++) {
				at[j] = (float) p[first * 3 + j];
			}
			for (int j = 0; j < sides * 2; j++) {
				uv[j] = t ? (float) t[first * 2 + j] : 0;
			}
			continue;
		}
		float ends[2][3];
		for (int j = 0; j < 2; j++) {
			const int32_t* const e = p + (i * given + (kind == SHAPE_LINES ? j : 0)) * 3;
			placed(s, (float[3]) { (float) e[0], (float) e[1], (float) e[2] }, ends[j]);
		}
		// How far each corner is from its end, across and down
		float x[4], y[4];
		if (kind == SHAPE_SPRITES) {
			const int32_t* const g = t ? t + (coordKind == 1 ? 0 : i * 8) : (const int32_t[8]) { 0 };
			float const z = ends[0][2];
			bool const inDots = g[7] & 1, still = g[7] & 2;
			float w = (float) g[0] / 2, h = (float) g[1] / 2;
			if (inDots) {
				float const away = !deep ? 1 : still ? z : s[SHADE_NEAR];
				w *= s[SHADE_DOT] * away;
				h *= s[SHADE_DOT + 1] * away;
			} else if (still && deep) {
				w *= z / s[SHADE_NEAR];
				h *= z / s[SHADE_NEAR];
			}
			double const angle = (g[2] & 4095) * (3.14159265358979323846 / 2048);
			float const sine = (float) mathSin(angle), cosine = (float) mathCos(angle);
			for (int j = 0; j < 4; j++) {
				float const a = j & 1 ? w : -w, b = j & 2 ? h : -h;
				x[j] = a * cosine - b * sine;
				y[j] = a * sine + b * cosine;
				uv[j * 2] = (float) g[j & 1 ? 5 : 3];
				uv[j * 2 + 1] = (float) g[j & 2 ? 6 : 4];
			}
		} else {
			// Half a dot to each side, for a line along it
			float const za = deep ? ends[0][2] : 1, zb = deep ? ends[1][2] : 1;
			float along[2] = { 1, 0 };
			if (kind == SHAPE_LINES && za > 0 && zb > 0 && s[SHADE_DOT] != 0 && s[SHADE_DOT + 1] != 0) {
				float const dx = (ends[1][0] / zb - ends[0][0] / za) / s[SHADE_DOT], dy = (ends[1][1] / zb - ends[0][1] / za) / s[SHADE_DOT + 1];
				float const length = sqrtf(dx * dx + dy * dy);
				along[0] = length > 0 ? dx / length : 1;
				along[1] = length > 0 ? dy / length : 0;
			}
			for (int j = 0; j < 4; j++) {
				float const away = (j & 1 ? zb : za) * 0.5f, a = j & 1 ? away : -away, b = j & 2 ? away : -away;
				x[j] = (along[0] * a - along[1] * b) * s[SHADE_DOT];
				y[j] = (along[1] * a + along[0] * b) * s[SHADE_DOT + 1];
				uv[j * 2] = uv[j * 2 + 1] = 0;
			}
		}
		for (int j = 0; j < 4; j++) {
			at[j * 3] = ends[j & 1][0] + x[j];
			at[j * 3 + 1] = ends[j & 1][1] + y[j];
			at[j * 3 + 2] = ends[j & 1][2];
		}
	}
	if ((uint32_t) n < lengthCount) {
		lengths[n] = 0;
	}
	vm->s->left -= 40 + (int32_t) corners * 12;
	args[0] = (int32_t) corners;
	return NATIVE_OK;
}

// --- What a ray meets

// (indices, lengths, positions, cull, clockwise, ray, hit, corners)
NATIVE(renderPick) {
	uint32_t indexCount, stripCount, length, cornerCount;
	const int32_t* const indices = array(vm, REF(0), T_INT, &indexCount);
	const int32_t* const lengths = array(vm, REF(1), T_INT, &stripCount);
	const float* const p = array(vm, REF(2), T_FLOAT, &length);
	const float* const ray = floats(vm, REF(5), 6);
	float* const hit = floats(vm, REF(6), 3);
	int32_t* const corners = array(vm, REF(7), T_INT, &cornerCount);
	if (!indices || !lengths || !p || !ray || !hit || cornerCount < 3) {
		return bad(vm);
	}
	int const cull = args[3];
	bool const clockwise = args[4];
	bool found = false;
	uint32_t const count = length / 3;
	const float* const way = ray + 3;
	uint64_t at = 0;
	int64_t triangles = 0;
	for (uint32_t s = 0; s < stripCount; s++) {
		int64_t const n = lengths[s];
		if (n < 3 || (uint64_t) n > indexCount - at) {
			break;
		}
		for (int64_t i = 0; i + 2 < n; i++) {
			uint32_t const k[3] = { (uint32_t) indices[at + (uint64_t) (i + (i & 1))], (uint32_t) indices[at + (uint64_t) (i + 1 - (i & 1))],
				(uint32_t) indices[at + (uint64_t) (i + 2)] };
			triangles++;
			if (k[0] >= count || k[1] >= count || k[2] >= count) {
				continue;
			}
			const float* const a = p + k[0] * 3;
			float e[3], f[3], g[3], h[3], t[3];
			for (int j = 0; j < 3; j++) {
				e[j] = p[k[1] * 3 + (uint32_t) j] - a[j];
				f[j] = p[k[2] * 3 + (uint32_t) j] - a[j];
				t[j] = ray[j] - a[j];
			}
			#define CROSS(o, a, b) (o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0])
			CROSS(g, way, f);
			float const size = dot(e, g);   // over 0 when it's met from the side it goes against the clock on
			if (size == 0 || size != size) {
				continue;
			}
			bool const front = (size > 0) != clockwise;
			if (cull == (front ? 2 : 1)) {
				continue;
			}
			float const by = 1 / size, u = dot(t, g) * by;
			CROSS(h, t, e);
			#undef CROSS
			float const v = dot(way, h) * by, far = dot(f, h) * by;
			if (u >= 0 && v >= 0 && u + v <= 1 && far >= 0 && far < hit[0]) {
				hit[0] = far;
				hit[1] = u;
				hit[2] = v;
				memcpy(corners, k, sizeof(k));
				found = true;
			}
		}
		at += (uint64_t) n;
	}
	args[0] = found;
	int64_t const time = 40 + triangles * 12;
	vm->s->left -= (int32_t) (time < 1 << 24 ? time : 1 << 24);
	return NATIVE_OK;
}

// --- Image2D's bytes

// (out, from, format)
NATIVE(renderUnpack) {
	static const uint8_t bytes[] = { 1, 1, 2, 3, 4 };
	uint32_t length, fromLength;
	uint32_t* const out = array(vm, REF(0), T_INT, &length);
	const uint8_t* const from = array(vm, REF(1), T_BYTE, &fromLength);
	if (!out || !from || args[2] < FORMAT_ALPHA || args[2] > FORMAT_RGBA) {
		return bad(vm);
	}
	uint32_t const there = fromLength / bytes[args[2] - FORMAT_ALPHA], n = there < length ? there : length;
	for (uint32_t i = 0; i < n; i++) {
		out[i] = colorAt(from, NULL, args[2], i);
	}
	payDrawing(vm, n);
	return NATIVE_OK;
}

NATIVE(renderPack) {
	static const uint8_t bytes[] = { 1, 1, 2, 3, 4 };
	uint32_t length, fromLength;
	uint8_t* const out = array(vm, REF(0), T_BYTE, &length);
	const uint32_t* const from = array(vm, REF(1), T_INT, &fromLength);
	if (!out || !from || args[2] < FORMAT_ALPHA || args[2] > FORMAT_RGBA) {
		return bad(vm);
	}
	int const format = args[2];
	uint32_t const each = bytes[format - FORMAT_ALPHA], room = length / each, n = room < fromLength ? room : fromLength;
	for (uint32_t i = 0; i < n; i++) {
		uint8_t* const o = out + i * each;
		uint32_t const c = from[i], r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255;
		if (format == FORMAT_ALPHA) {
			o[0] = (uint8_t) (c >> 24);
		} else if (format < FORMAT_RGB) {
			o[0] = (uint8_t) ((r * 77 + g * 150 + b * 29 + 128) >> 8);
			if (format == FORMAT_LUMINANCE_ALPHA) {
				o[1] = (uint8_t) (c >> 24);
			}
		} else {
			o[0] = (uint8_t) r;
			o[1] = (uint8_t) g;
			o[2] = (uint8_t) b;
			if (format == FORMAT_RGBA) {
				o[3] = (uint8_t) (c >> 24);
			}
		}
	}
	payDrawing(vm, n);
	return NATIVE_OK;
}

// (data, from, count, size)
NATIVE(renderInflate) {
	uint32_t length;
	if (!REF(0) || typeOf(vm, REF(0)) != TYPE(T_BYTE, 1)) {
		return throwNew(vm, "java/lang/NullPointerException", NULL);
	}
	arrayData(vm, REF(0), &length);
	if (args[1] < 0 || args[2] < 0 || args[3] < 0 || (int64_t) args[1] + args[2] > length) {
		return throwNew(vm, "java/lang/ArrayIndexOutOfBoundsException", NULL);
	}
	// (Nothing's packed smaller than a thousandth of itself)
	if (args[3] / 1100 > args[2]) {
		args[0] = 0;
		return NATIVE_OK;
	}
	Ref const made = newArray(vm, TYPE(T_BYTE, 1), args[3]);
	if (!made) {
		return NATIVE_THROW;
	}
	uint32_t room;
	const uint8_t* const from = arrayData(vm, REF(0), &length) + args[1];
	uint8_t* const to = arrayData(vm, made, &room);
	tinfl_decompressor* const d = malloc(sizeof(*d));
	bool good = false;
	if (d) {
		tinfl_init(d);
		size_t in = (size_t) args[2], out = room;
		tinfl_status const done = tinfl_decompress(d, from, &in, to, to, &out, TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
		good = done >= TINFL_STATUS_DONE && out == room;
	}
	free(d);
	vm->s->left -= 200 + args[3] / 4;
	args[0] = good ? (int32_t) made : 0;
	return NATIVE_OK;
}

const struct NativeName renderNatives[] = {
	{ "arq/Render.draw([Ljava/lang/Object;[I[F)V", renderDraw },
	{ "arq/Render.image([Ljava/lang/Object;[I[F)V", renderImage },
	{ "arq/Render.clear([Ljava/lang/Object;[I)V", renderClear },
	{ "arq/Render.multiply([F[F[F)V", renderMultiply },
	{ "arq/Render.invert([F[F)Z", renderInvert },
	{ "arq/Render.compose([F[F[F)V", renderCompose },
	{ "arq/Render.transform([F[F)V", renderTransform },
	{ "arq/Render.atan2(DD)D", renderAtan2 },
	{ "arq/Render.slerp([F[FIIF)V", renderSlerp },
	{ "arq/Render.squad([F[FIIIIFFF)V", renderSquad },
	{ "arq/Render.mix([FLjava/lang/Object;IIF[FFZ)V", renderMix },
	{ "arq/Render.bone([F[F[F[F[F[FIIF)V", renderBone },
	{ "arq/Render.bones([F[F[F[F[F)V", renderBones },
	{ "arq/Render.shade([F[F[F[F[F[F[II[F)V", renderShade },
	{ "arq/Render.shapes([F[F[F[F[I[III[II[II[II[II[F)I", renderShapes },
	{ "arq/Render.pick([I[I[FIZ[F[F[I)Z", renderPick },
	{ "arq/Render.unpack([I[BI)V", renderUnpack },
	{ "arq/Render.pack([B[II)V", renderPack },
	{ "arq/Render.inflate([BIII)[B", renderInflate },
	{ NULL, NULL },
};
