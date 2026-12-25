/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */
#include "libretro.h"
#include "files.h"
#include "options.h"
#include "phone/package.h"
#include "vm/vm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static retro_environment_t environ_cb;
static retro_video_refresh_t video_cb;
static retro_audio_sample_batch_t audio_batch_cb;
static retro_input_poll_t input_poll_cb;
static retro_input_state_t input_state_cb;
static retro_log_printf_t logger;

enum { WIDEST = 480, TALLEST = 800, SOUND_HZ = 44100, HEAP_SIZE = 8 << 20 };

static struct Package package;
static struct Vm* vm;
static uint32_t picture[WIDEST * TALLEST];
static int width = 240, height = 320, budget;

// --- The options

#define SIZE(w, h) { #w "x" #h, #w " x " #h }

static struct retro_core_option_v2_definition optionDefinitions[] = {
	{ "arq_j2me_screen", "Screen Size", NULL,
		"The phone's screen, in dots. Games were made for one size, or came in a version for each. Applies when a game is loaded.",
		NULL, "system", { SIZE(96, 65), SIZE(101, 80), SIZE(120, 160), SIZE(128, 128), SIZE(128, 160), SIZE(132, 176), SIZE(176, 208),
			SIZE(176, 220), SIZE(208, 208), SIZE(240, 320), SIZE(320, 240), SIZE(240, 400), SIZE(360, 640), SIZE(480, 800),
			{ NULL, NULL } }, "240x320" },
	{ "arq_j2me_speed", "Phone Speed", NULL,
		"How much work the phone does in a frame. Games that run as fast as they can want a slower one, and heavy games a faster one.",
		NULL, "system", { { "50", "Slow" }, { "100", "Normal" }, { "200", "Fast" }, { "400", "Fastest" }, { NULL, NULL } }, "100" },
	{ NULL, NULL, NULL, NULL, NULL, NULL, { { NULL, NULL } }, NULL },
};

static struct retro_core_option_v2_category categories[] = {
	{ "system", "System", "The phone." },
	{ NULL, NULL, NULL },
};
static struct retro_core_options_v2 options = { categories, optionDefinitions };

static void readOptions(void) {
	optionsRefresh(environ_cb);
	static const struct OptionChoice speeds[] = { { "50", 50 }, { "100", 100 }, { "200", 200 }, { "400", 400 } };
	budget = 4000 * optionChoice(environ_cb, "arq_j2me_speed", speeds, sizeof(speeds) / sizeof(*speeds), 100);
}

static void readScreen(void) {
	const char* const size = optionValue(environ_cb, "arq_j2me_screen");
	int w, h;
	if (size && sscanf(size, "%dx%d", &w, &h) == 2 && w > 0 && w <= WIDEST && h > 0 && h <= TALLEST) {
		width = w;
		height = h;
	}
}

// --- The frontend

void retro_set_environment(retro_environment_t cb) {
	environ_cb = cb;
	bool noGame = false;
	cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &noGame);
	// (A .zip as it is: its .jad would be lost if the frontend took the .jar out)
	static const struct retro_system_content_info_override whole[] = { { "jar|jad|zip", false, false }, { NULL, false, false } };
	cb(RETRO_ENVIRONMENT_SET_CONTENT_INFO_OVERRIDE, (void*) whole);
	arqVfsSetup(cb);
	optionsGive(cb, &options);
	struct retro_log_callback log;
	logger = cb(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &log) ? log.log : NULL;
}

void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void) cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_batch_cb = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { input_poll_cb = cb; }
void retro_set_input_state(retro_input_state_t cb) { input_state_cb = cb; }
void retro_init(void) {}
void retro_deinit(void) {}
unsigned retro_api_version(void) { return RETRO_API_VERSION; }
void retro_set_controller_port_device(unsigned port, unsigned device) { (void) port, (void) device; }

void retro_get_system_info(struct retro_system_info* info) {
	memset(info, 0, sizeof(*info));
	info->library_name = "arqJ2ME";
	info->library_version = "0.1";
	info->valid_extensions = "jar|jad|zip";
	info->need_fullpath = false;
	info->block_extract = true;
}

void retro_get_system_av_info(struct retro_system_av_info* info) {
	memset(info, 0, sizeof(*info));
	info->geometry.base_width = (unsigned) width;
	info->geometry.base_height = (unsigned) height;
	info->geometry.max_width = WIDEST;
	info->geometry.max_height = TALLEST;
	info->geometry.aspect_ratio = (float) width / (float) height;
	info->timing.fps = 60;
	info->timing.sample_rate = SOUND_HZ;
}

unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }

void retro_run(void) {
	input_poll_cb();
	bool updated = false;
	if (environ_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &updated) && updated) {
		readOptions();
	}
	vmFrame(vm, budget);
	static const int16_t silence[SOUND_HZ / 60][2];
	audio_batch_cb(silence[0], SOUND_HZ / 60);
	video_cb(picture, (unsigned) width, (unsigned) height, (size_t) width * sizeof(*picture));
}

// --- Loading

// What a program prints, a line at a time
static void print(void* user, const char* text, size_t length) {
	(void) user;
	static char line[512];
	static size_t at;
	for (size_t i = 0; i < length; i++) {
		if (text[i] != '\n' && at < sizeof(line) - 1) {
			line[at++] = text[i];
			continue;
		}
		line[at] = 0;
		at = 0;
		if (logger) {
			logger(RETRO_LOG_INFO, "%s\n", line);
		}
	}
}

static void logLine(void* user, const char* text) {
	(void) user;
	if (logger) {
		logger(RETRO_LOG_WARN, "arqJ2ME: %s\n", text);
	}
}

// The player's date and time, as the phone's clock has it (its time zone is GMT)
static int64_t playersTime(void) {
	time_t const now = time(NULL);
	const struct tm* const t = localtime(&now);
	if (!t || t->tm_year < 100) {
		return 946684800000;
	}
	int64_t const years = t->tm_year - 100;
	int64_t const days = 10957 + 365 * years + (years + 3) / 4 + t->tm_yday;
	return (((days * 24 + t->tm_hour) * 60 + t->tm_min) * 60 + (t->tm_sec < 60 ? t->tm_sec : 59)) * 1000;
}

// The file of the same name with another extension, or name in the same folder
static uint8_t* readBeside(const char* path, const char* extension, const char* name, size_t* size) {
	char beside[4096];
	const char* const slash = strrchr(path, '/');
	const char* const dot = strrchr(path, '.');
	size_t const keep = name ? (slash ? (size_t) (slash + 1 - path) : 0) : dot && dot > slash ? (size_t) (dot - path) : strlen(path);
	if (keep + strlen(name ? name : extension) >= sizeof(beside)) {
		return NULL;
	}
	memcpy(beside, path, keep);
	strcpy(beside + keep, name ? name : extension);
	return arqReadFile(beside, size);
}

static bool openPackage(const struct retro_game_info* game) {
	const char* error = "the file can't be read";
	bool opened = false;
	size_t size = game->size;
	uint8_t* const read = game->data ? NULL : arqReadFile(game->path, &size);
	const uint8_t* const data = game->data ? game->data : read;
	if (data && game->path && arqHasExtension(game->path, "jad")) {
		// Its .jar is the file of the same name, or the one it names
		size_t jarSize = 0;
		uint8_t* jar = readBeside(game->path, ".jar", NULL, &jarSize);
		if (!jar) {
			char* const jad = calloc(1, size + 1);
			struct Package named = { .descriptor = jad ? memcpy(jad, data, size) : NULL };
			char url[1024];
			if (packageAttribute(&named, "MIDlet-Jar-URL", url, sizeof(url))) {
				const char* const slash = strrchr(url, '/');
				jar = readBeside(game->path, NULL, slash ? slash + 1 : url, &jarSize);
			}
			free(jad);
		}
		error = "the .jad's .jar isn't beside it";
		opened = jar && packageOpen(&package, jar, jarSize, &error);
		free(jar);
		if (opened) {
			packageDescribe(&package, data, size);
		}
	} else if (data) {
		opened = packageOpen(&package, data, size, &error);
		if (opened && !package.descriptor && game->path) {
			size_t jadSize = 0;
			uint8_t* const jad = readBeside(game->path, ".jad", NULL, &jadSize);
			if (jad) {
				packageDescribe(&package, jad, jadSize);
			}
			free(jad);
		}
	}
	free(read);
	if (!opened) {
		arqLoadError(environ_cb, logger, "arqJ2ME", "%s", error);
	}
	return opened;
}

static bool start(void) {
	char main[256];
	if (!packageAttribute(&package, "Main-Class", main, sizeof(main))) {
		arqLoadError(environ_cb, logger, "arqJ2ME", "phone games (MIDlets) don't run yet, only programs with a main");
		return false;
	}
	for (char* c = main; *c; c++) {
		*c = *c == '.' ? '/' : *c;
	}
	struct VmConfig const config = { .jar = package.jar, .jarSize = package.jarSize, .heapSize = HEAP_SIZE, .startMs = playersTime(),
		.main = main, .print = print, .log = logLine };
	char error[256];
	vm = vmOpen(&config, error, sizeof(error));
	if (!vm) {
		arqLoadError(environ_cb, logger, "arqJ2ME", "%s", error);
	}
	return vm;
}

void retro_unload_game(void) {
	vmClose(vm);
	vm = NULL;
	packageClose(&package);
}

bool retro_load_game(const struct retro_game_info* game) {
	enum retro_pixel_format format = RETRO_PIXEL_FORMAT_XRGB8888;
	if (!game || !environ_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format)) {
		return false;
	}
	readOptions();
	readScreen();
	if (!openPackage(game) || !start()) {
		retro_unload_game();
		return false;
	}
	return true;
}

bool retro_load_game_special(unsigned type, const struct retro_game_info* info, size_t num) {
	(void) type, (void) info, (void) num;
	return false;
}

void retro_reset(void) {
	struct Vm* const old = vm;
	if (start()) {
		vmClose(old);
	} else {
		vm = old;
	}
}

size_t retro_serialize_size(void) { return vm ? vmStateSize(vm) : 0; }

bool retro_serialize(void* data, size_t size) {
	if (!vm || size < vmStateSize(vm)) {
		return false;
	}
	vmSave(vm, data);
	return true;
}

bool retro_unserialize(const void* data, size_t size) { return vm && vmLoad(vm, data, size); }

void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned index, bool enabled, const char* code) {
	(void) index, (void) enabled, (void) code;
}

void* retro_get_memory_data(unsigned id) { return vm && id == RETRO_MEMORY_SYSTEM_RAM ? vm->heap : NULL; }
size_t retro_get_memory_size(unsigned id) { return vm && id == RETRO_MEMORY_SYSTEM_RAM ? vm->s->heapSize : 0; }
