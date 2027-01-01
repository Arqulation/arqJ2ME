cmake_minimum_required(VERSION 3.13)
project(arqJ2ME C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_compile_options(-Wall -Wextra -Wno-unused-parameter)

if(CMAKE_SYSTEM_PROCESSOR MATCHES "^arm" AND NOT CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
	include(CheckCSourceCompiles)
	check_c_source_compiles("#if !defined(__ARM_ARCH) || __ARM_ARCH < 7 || __ARM_ARCH_PROFILE == 'M'
#error not ARMv7-A or later
#endif
int main(void) { return 0; }" ARQ_J2ME_THUMB2)
	# Thumb-2's smaller machine code improves i-cache locality and cuts the binary's size
	if(ARQ_J2ME_THUMB2)
		add_compile_options(-mthumb)
		add_link_options(-mthumb)
	endif()
endif()

# Arqulators, from the arqulators submodule (git submodule update --init): libretro.h and the libretro core's
# options and files, reading a .jar, and the app.
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/arqulators/CMakeLists.txt)
	message(FATAL_ERROR "arqJ2ME builds with the arqulators submodule: git submodule update --init")
endif()
add_subdirectory(arqulators)

# The phone's letters: the app's font and the ones it hasn't, as C arrays
set(fonts ${CMAKE_CURRENT_SOURCE_DIR}/arqulators/app/fonts)
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/phone-fonts.inc
	COMMAND ${CMAKE_COMMAND} "-DFONTS=${fonts}/Inter-Medium.otf|${fonts}/Inter-SemiBold.otf|${CMAKE_CURRENT_SOURCE_DIR}/src/phone/letters.bin|${CMAKE_CURRENT_SOURCE_DIR}/src/phone/scripts.ttf" -DOUT=${CMAKE_CURRENT_BINARY_DIR}/phone-fonts.inc -P ${fonts}/embed.cmake
	DEPENDS ${fonts}/Inter-Medium.otf ${fonts}/Inter-SemiBold.otf ${CMAKE_CURRENT_SOURCE_DIR}/src/phone/letters.bin ${CMAKE_CURRENT_SOURCE_DIR}/src/phone/scripts.ttf ${fonts}/embed.cmake VERBATIM)

# FAAD2's AAC decoder, working in whole numbers, without the kinds no phone's games had
file(GLOB faad2 ${CMAKE_CURRENT_SOURCE_DIR}/deps/faad2/libfaad/*.c)
add_library(faad2 STATIC ${faad2})
target_include_directories(faad2 PUBLIC deps/faad2/include PRIVATE deps/faad2/libfaad)
target_compile_definitions(faad2 PRIVATE FIXED_POINT LC_ONLY_DECODER DISABLE_PS FAAD_PLAIN_C PACKAGE_VERSION="2.11.4" STDC_HEADERS=1 HAVE_STDINT_H=1
	HAVE_INTTYPES_H=1 HAVE_STRING_H=1)
# (Sums in it go past 32 bits with a damaged file: they wrap around, on every host)
target_compile_options(faad2 PRIVATE -O2 -w -fwrapv)

# The machine. Its class library is in src/vm/library.inc, made from src/lib by tools/mklib.py.
add_library(arq_j2me STATIC src/vm/vm.c src/vm/load.c src/vm/check.c src/vm/heap.c src/vm/threads.c src/vm/interpret.c
	src/vm/support.c src/vm/numbers.c src/vm/natives.c src/vm/library.c src/phone/package.c src/phone/phone.c src/phone/graphics.c
	src/phone/fonts.c src/phone/scripts.c src/phone/size.c src/phone/png.c src/phone/jpeg.c src/phone/bitmaps.c src/phone/seen.c src/phone/store.c src/phone/files.c src/phone/sound.c src/phone/tunes.c src/phone/amr.c src/phone/mp3.c src/phone/aac.c src/phone/recording.c src/phone/gsm.c src/phone/nokia.c src/phone/render.c
	${CMAKE_CURRENT_BINARY_DIR}/phone-fonts.inc)
target_include_directories(arq_j2me PUBLIC src PRIVATE arqulators arqulators/deps/libchdr/deps/miniz-3.1.1 arqulators/app ${CMAKE_CURRENT_BINARY_DIR})
find_package(Threads REQUIRED)
target_link_libraries(arq_j2me PRIVATE miniz faad2 arqulators-common PUBLIC Threads::Threads m)
# (Java's arithmetic is the same on every host: no fused multiply-add, no x87)
target_compile_options(arq_j2me PRIVATE -O3 -falign-functions=64 -ffp-contract=off)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(i.86|x86)$")
	target_compile_options(arq_j2me PRIVATE -msse2 -mfpmath=sse)
endif()
# (One dispatch for each bytecode, not one they all share)
if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
	set_source_files_properties(src/vm/interpret.c PROPERTIES COMPILE_OPTIONS "-O2;-fno-gcse;-fno-crossjumping")
endif()
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo)
if(ipo)
	set_property(TARGET arq_j2me PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
	# (CMake doesn't tell the link of a target that isn't optimized so itself. Clang has to know: only then does it have
	# the linker make thread-local variables the way Android before 10 can load)
	if(ANDROID)
		target_link_options(arq_j2me INTERFACE -flto=thin)
	endif()
endif()

# The headless runner: a program's output, and checks that save states replay exactly
add_executable(vmrun tests/vmrun.c)
target_link_libraries(vmrun arq_j2me)

# Runs a phone game: keys at given frames, pictures of others, and the same check
add_executable(phonerun tests/phonerun.c)
target_link_libraries(phonerun arq_j2me)

# Loads games, and runs damaged programs and states, for a build with the sanitizers
add_executable(vmfuzz EXCLUDE_FROM_ALL tests/vmfuzz.c)
target_include_directories(vmfuzz PRIVATE arqulators/deps/libchdr/deps/miniz-3.1.1)
target_link_libraries(vmfuzz arq_j2me miniz)
add_executable(amrcheck EXCLUDE_FROM_ALL tests/amrcheck.c)
target_link_libraries(amrcheck arq_j2me)
add_executable(mediafuzz EXCLUDE_FROM_ALL tests/mediafuzz.c)
target_include_directories(mediafuzz PRIVATE arqulators/deps/libchdr/deps/miniz-3.1.1)
target_link_libraries(mediafuzz arq_j2me miniz)

# The libretro core, with Arqulators' libretro pieces (core options, files) and RetroArch's archive reading
# for games in a .zip or .7z
add_library(arq_j2me_libretro SHARED libretro/libretro.c)
if(ANDROID)
	set_target_properties(arq_j2me_libretro PROPERTIES OUTPUT_NAME arq_j2me_libretro_android)
endif()
target_link_libraries(arq_j2me_libretro arq_j2me arqulators-libretro arqulators-archive ZLIB::ZLIB m)
set_target_properties(arq_j2me_libretro PROPERTIES PREFIX "")
target_link_options(arq_j2me_libretro PRIVATE -Wl,--version-script=${ARQULATORS_LINK_SCRIPT} -Wl,--no-undefined)

# arq_j2me, the standalone app: Arqulators' (arqulators/app) with the core linked in, named by app.cmake
option(ARQ_J2ME_APP "Build arq_j2me, the standalone SDL2 app" OFF)
# (The whole of the core's library, so a name that both it and the app have stops the build, not the game)
if(ARQ_J2ME_APP)
	arqulators_app(arq_j2me-app DESCRIPTOR ${CMAKE_CURRENT_SOURCE_DIR}/app.cmake
		SOURCES libretro/libretro.c app/hooks.c INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/libretro
		LIBS -Wl,--whole-archive arq_j2me -Wl,--no-whole-archive arqulators-libretro)
endif()

# Drives the libretro core like a frontend and checks save states replay exactly
add_executable(coretest tests/coretest.c)
target_include_directories(coretest PRIVATE arqulators/libretro)
target_link_libraries(coretest ZLIB::ZLIB dl)
