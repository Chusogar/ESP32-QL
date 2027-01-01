/*
ESP32-QL, the PC port (Windows, Linux): the window (SDL2). The emulator runs
as on the ESP32 (app_main: QLemu::setup, QLemu::loop) in its own thread; this
one shows its framebuffer (the VGA's, 512x256, each pixel 2x3 as the VGA's
1024x768) and passes the keys on.

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <thread>
#include <atomic>
#include <vector>
#ifdef _WIN32
#include <process.h>
#include <fcntl.h>
#else
#include <unistd.h>
#endif

#include "fabgl.h"
#include "Video.h"
#include "ESPConfig.h"

extern "C" void app_main();

static char **saved_argv;
static std::atomic<bool> restart_wanted(false);

// the ESP32's restart: the program again (its settings kept in esp32-ql.ini)
void pc_restart()
{
    restart_wanted = true;
}

static void do_restart()
{
    SDL_Quit();
#ifdef _WIN32
    _execv(saved_argv[0], saved_argv);
#else
    execv("/proc/self/exe", saved_argv);
    execv(saved_argv[0], saved_argv);
#endif
    exit(0);
}

// the VGA's 6-bit colours (R bits 0-1, G 2-3, B 4-5)
static uint32_t palette[64];

// for tests: keys pressed at given times, the picture saved then the end
struct TimedKey { Uint32 at; SDL_Scancode sc; bool shift; int phase; };
static std::vector<TimedKey> timed_keys;
static const char *shot_file = NULL;
static Uint32 shot_at = 0;

static void save_shot(SDL_Texture *tex, const char *file)
{
    (void)tex;
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, 512, 768, 32, SDL_PIXELFORMAT_ARGB8888);
    uint8_t **fb = VIDEO::vga.frameBuffer;
    for (int y = 0; fb && y < 768; y++)
        for (int x = 0; x < 512; x++)
            ((uint32_t *)((uint8_t *)s->pixels + y * s->pitch))[x] = palette[fb[y / 3][x ^ 2] & 0x3f];
    SDL_SaveBMP(s, file);
    SDL_FreeSurface(s);
}

int main(int argc, char **argv)
{
    saved_argv = argv;
#ifdef _WIN32
    // files in binary mode, as on the ESP32 (the file browser's index files
    // are read at fixed offsets)
    _fmode = _O_BINARY;
#endif

    // --key <seconds> <key name> (SDL's names: F12, Return, A..., Shift+A), --screenshot <file.bmp> <seconds>
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--key") && i + 2 < argc) {
            const char *name = argv[i + 2];
            const bool shift = !strncmp(name, "Shift+", 6);
            timed_keys.push_back({(Uint32)(atof(argv[i + 1]) * 1000), SDL_GetScancodeFromName(shift ? name + 6 : name), shift, 0});
            i += 2;
        } else if (!strcmp(argv[i], "--screenshot") && i + 2 < argc) {
            shot_file = argv[i + 1];
            shot_at = (Uint32)(atof(argv[i + 2]) * 1000);
            i += 2;
        }
    }

    // the program's folder: its settings and its "SD card" (the folder sd)
    if (char *base = SDL_GetBasePath()) {
#ifdef _WIN32
        _chdir(base);
#else
        if (chdir(base) != 0) {}
#endif
        SDL_free(base);
    }
    mkdir(MOUNT_POINT_SD, 0775);
    mkdir(MOUNT_POINT_SD "/ql", 0775);

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

    SDL_Window *win = SDL_CreateWindow("ESP32-QL", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1024, 768,
                                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_RenderSetLogicalSize(ren, 1024, 768);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 512, 768);

    for (int c = 0; c < 64; c++)
        palette[c] = 0xff000000u | ((c & 3) * 85u) << 16 | (((c >> 2) & 3) * 85u) << 8 | ((c >> 4) & 3) * 85u;

    // the emulator, as on the ESP32
    std::thread([] { app_main(); }).detach();

    bool full = false;
    for (;;) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT:
                SDL_Quit();
                _Exit(0);
            case SDL_KEYDOWN:
            case SDL_KEYUP: {
                const SDL_Keymod mod = SDL_GetModState();
                // Alt+Enter: full screen (the window's, not the QL's)
                if (e.type == SDL_KEYDOWN && e.key.keysym.scancode == SDL_SCANCODE_RETURN && (mod & KMOD_ALT)) {
                    full = !full;
                    SDL_SetWindowFullscreen(win, full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                    break;
                }
                // the key's repeats only for the OSD's menus (the QL repeats its keys itself)
                if (e.key.repeat && !VIDEO::OSD) break;
                pc_keyboard_event(e.key.keysym.scancode, e.type == SDL_KEYDOWN, (mod & KMOD_SHIFT) != 0,
                                  (mod & KMOD_CTRL) != 0, (mod & KMOD_ALT) != 0, (mod & KMOD_CAPS) != 0);
                break;
            }
            default:
                break;
            }
        }
        if (restart_wanted) do_restart();
        // (a key: down, up 100 ms later; with Shift+, SHIFT down 100 ms before and up 100 ms after)
        for (auto &k : timed_keys) {
            const int steps = k.shift ? 4 : 2;
            if (k.phase < steps && SDL_GetTicks() >= k.at + k.phase * 100) {
                const int step = k.shift ? k.phase : k.phase + 1;
                if (step == 0) pc_keyboard_event(SDL_SCANCODE_LSHIFT, true, true, false, false, false);
                else if (step == 1) pc_keyboard_event(k.sc, true, k.shift, false, false, false);
                else if (step == 2) pc_keyboard_event(k.sc, false, k.shift, false, false, false);
                else pc_keyboard_event(SDL_SCANCODE_LSHIFT, false, false, false, false, false);
                k.phase++;
            }
        }
        if (shot_file && SDL_GetTicks() >= shot_at) {
            save_shot(tex, shot_file);
            SDL_Quit();
            _Exit(0);
        }

        // the framebuffer (the DMA's byte order: pixel x at x ^ 2), each line
        // three times, the third black with scanlines
        uint8_t **fb = VIDEO::vga.frameBuffer;
        void *pixels;
        int pitch;
        if (fb && SDL_LockTexture(tex, NULL, &pixels, &pitch) == 0) {
            const bool scan = VIDEO::vga.mode == VMODE_QL_SCANLINES;
            const int h = VIDEO::vga.yres < 256 ? VIDEO::vga.yres : 256;
            for (int y = 0; y < h; y++) {
                const uint8_t *src = fb[y];
                uint32_t *d0 = (uint32_t *)((uint8_t *)pixels + (y * 3) * pitch);
                for (int x = 0; x < 512; x++) d0[x] = palette[src[x ^ 2] & 0x3f];
                memcpy((uint8_t *)d0 + pitch, d0, 512 * 4);
                if (scan) memset((uint8_t *)d0 + 2 * pitch, 0, 512 * 4);
                else memcpy((uint8_t *)d0 + 2 * pitch, d0, 512 * 4);
            }
            SDL_UnlockTexture(tex);
        }
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
        // about 60 Hz (vsync, or this without it)
        static Uint32 next = 0;
        const Uint32 now = SDL_GetTicks();
        if (next > now && next - now <= 17) SDL_Delay(next - now);
        next = (next > now && next - now <= 17 ? next : SDL_GetTicks()) + 16;
    }
}
