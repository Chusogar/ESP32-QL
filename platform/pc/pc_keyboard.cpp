/*
ESP32-QL, the PC port (and the RP2350's USB keyboard): the PC's keyboard as
FabGL's virtual keys (the US
layout's, by the key's place: the emulator maps them to the QL's keys at the
same places, whatever the PC's layout).

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#include "fabgl.h"

#include <deque>
#include <set>
#include <string.h>

#ifdef QL_RP2350
// the RP2350 port: the USB keyboard's HID usages, which SDL's scancodes are
// (rp_usb.cpp); one core, no locks: a wait polls the USB
#include "rp_scancodes.h"
#include "pico/time.h"
struct ql_nolock { template <typename T> ql_nolock(T &) {} };
typedef ql_nolock lock_guard_t;
static int m;
#else
#include <SDL.h>
#include <chrono>
#include <condition_variable>
#include <mutex>
static std::mutex m;
static std::condition_variable cv;
typedef std::lock_guard<std::mutex> lock_guard_t;
#endif

using namespace fabgl;
using namespace std;
static deque<VirtualKeyItem> queue_;
static set<int> down_;
static Keyboard the_keyboard;

Keyboard *PS2Controller::keyboard() { return &the_keyboard; }

// a key: its virtual key alone and with SHIFT (US layout), its ASCII
struct KeyDef { SDL_Scancode sc; VirtualKey vk, vk_shift; char a, a_shift; };

static const KeyDef keys[] = {
    {SDL_SCANCODE_1, VK_1, VK_EXCLAIM, '1', '!'}, {SDL_SCANCODE_2, VK_2, VK_AT, '2', '@'},
    {SDL_SCANCODE_3, VK_3, VK_HASH, '3', '#'}, {SDL_SCANCODE_4, VK_4, VK_DOLLAR, '4', '$'},
    {SDL_SCANCODE_5, VK_5, VK_PERCENT, '5', '%'}, {SDL_SCANCODE_6, VK_6, VK_CARET, '6', '^'},
    {SDL_SCANCODE_7, VK_7, VK_AMPERSAND, '7', '&'}, {SDL_SCANCODE_8, VK_8, VK_ASTERISK, '8', '*'},
    {SDL_SCANCODE_9, VK_9, VK_LEFTPAREN, '9', '('}, {SDL_SCANCODE_0, VK_0, VK_RIGHTPAREN, '0', ')'},
    {SDL_SCANCODE_MINUS, VK_MINUS, VK_UNDERSCORE, '-', '_'}, {SDL_SCANCODE_EQUALS, VK_EQUALS, VK_PLUS, '=', '+'},
    {SDL_SCANCODE_GRAVE, VK_GRAVEACCENT, VK_TILDE, '`', '~'},
    {SDL_SCANCODE_LEFTBRACKET, VK_LEFTBRACKET, VK_LEFTBRACE, '[', '{'},
    {SDL_SCANCODE_RIGHTBRACKET, VK_RIGHTBRACKET, VK_RIGHTBRACE, ']', '}'},
    {SDL_SCANCODE_BACKSLASH, VK_BACKSLASH, VK_VERTICALBAR, '\\', '|'},
    {SDL_SCANCODE_NONUSBACKSLASH, VK_BACKSLASH, VK_VERTICALBAR, '\\', '|'},
    {SDL_SCANCODE_SEMICOLON, VK_SEMICOLON, VK_COLON, ';', ':'}, {SDL_SCANCODE_APOSTROPHE, VK_QUOTE, VK_QUOTEDBL, '\'', '"'},
    {SDL_SCANCODE_COMMA, VK_COMMA, VK_LESS, ',', '<'}, {SDL_SCANCODE_PERIOD, VK_PERIOD, VK_GREATER, '.', '>'},
    {SDL_SCANCODE_SLASH, VK_SLASH, VK_QUESTION, '/', '?'},
    {SDL_SCANCODE_SPACE, VK_SPACE, VK_SPACE, ' ', ' '}, {SDL_SCANCODE_RETURN, VK_RETURN, VK_RETURN, '\r', '\r'},
    {SDL_SCANCODE_ESCAPE, VK_ESCAPE, VK_ESCAPE, 0x1b, 0x1b}, {SDL_SCANCODE_TAB, VK_TAB, VK_TAB, '\t', '\t'},
    {SDL_SCANCODE_BACKSPACE, VK_BACKSPACE, VK_BACKSPACE, 8, 8}, {SDL_SCANCODE_DELETE, VK_DELETE, VK_DELETE, 0x7f, 0x7f},
    {SDL_SCANCODE_CAPSLOCK, VK_CAPSLOCK, VK_CAPSLOCK, 0, 0},
    {SDL_SCANCODE_LSHIFT, VK_LSHIFT, VK_LSHIFT, 0, 0}, {SDL_SCANCODE_RSHIFT, VK_RSHIFT, VK_RSHIFT, 0, 0},
    {SDL_SCANCODE_LCTRL, VK_LCTRL, VK_LCTRL, 0, 0}, {SDL_SCANCODE_RCTRL, VK_RCTRL, VK_RCTRL, 0, 0},
    {SDL_SCANCODE_LALT, VK_LALT, VK_LALT, 0, 0}, {SDL_SCANCODE_RALT, VK_RALT, VK_RALT, 0, 0},
    {SDL_SCANCODE_LGUI, VK_LGUI, VK_LGUI, 0, 0}, {SDL_SCANCODE_RGUI, VK_RGUI, VK_RGUI, 0, 0},
    {SDL_SCANCODE_UP, VK_UP, VK_UP, 0, 0}, {SDL_SCANCODE_DOWN, VK_DOWN, VK_DOWN, 0, 0},
    {SDL_SCANCODE_LEFT, VK_LEFT, VK_LEFT, 0, 0}, {SDL_SCANCODE_RIGHT, VK_RIGHT, VK_RIGHT, 0, 0},
    {SDL_SCANCODE_HOME, VK_HOME, VK_HOME, 0, 0}, {SDL_SCANCODE_END, VK_END, VK_END, 0, 0},
    {SDL_SCANCODE_PAGEUP, VK_PAGEUP, VK_PAGEUP, 0, 0}, {SDL_SCANCODE_PAGEDOWN, VK_PAGEDOWN, VK_PAGEDOWN, 0, 0},
    {SDL_SCANCODE_INSERT, VK_INSERT, VK_INSERT, 0, 0},
    {SDL_SCANCODE_PRINTSCREEN, VK_PRINTSCREEN, VK_PRINTSCREEN, 0, 0}, {SDL_SCANCODE_PAUSE, VK_PAUSE, VK_PAUSE, 0, 0},
    {SDL_SCANCODE_SCROLLLOCK, VK_SCROLLLOCK, VK_SCROLLLOCK, 0, 0}, {SDL_SCANCODE_NUMLOCKCLEAR, VK_NUMLOCK, VK_NUMLOCK, 0, 0},
    {SDL_SCANCODE_APPLICATION, VK_APPLICATION, VK_APPLICATION, 0, 0},
    {SDL_SCANCODE_F1, VK_F1, VK_F1, 0, 0}, {SDL_SCANCODE_F2, VK_F2, VK_F2, 0, 0}, {SDL_SCANCODE_F3, VK_F3, VK_F3, 0, 0},
    {SDL_SCANCODE_F4, VK_F4, VK_F4, 0, 0}, {SDL_SCANCODE_F5, VK_F5, VK_F5, 0, 0}, {SDL_SCANCODE_F6, VK_F6, VK_F6, 0, 0},
    {SDL_SCANCODE_F7, VK_F7, VK_F7, 0, 0}, {SDL_SCANCODE_F8, VK_F8, VK_F8, 0, 0}, {SDL_SCANCODE_F9, VK_F9, VK_F9, 0, 0},
    {SDL_SCANCODE_F10, VK_F10, VK_F10, 0, 0}, {SDL_SCANCODE_F11, VK_F11, VK_F11, 0, 0}, {SDL_SCANCODE_F12, VK_F12, VK_F12, 0, 0},
    {SDL_SCANCODE_KP_DIVIDE, VK_KP_DIVIDE, VK_KP_DIVIDE, '/', '/'}, {SDL_SCANCODE_KP_MULTIPLY, VK_KP_MULTIPLY, VK_KP_MULTIPLY, '*', '*'},
    {SDL_SCANCODE_KP_MINUS, VK_KP_MINUS, VK_KP_MINUS, '-', '-'}, {SDL_SCANCODE_KP_PLUS, VK_KP_PLUS, VK_KP_PLUS, '+', '+'},
    {SDL_SCANCODE_KP_ENTER, VK_KP_ENTER, VK_KP_ENTER, '\r', '\r'},
};

// the keypad: with NUM LOCK the digits, without it the cursor keys
struct KpDef { SDL_Scancode sc; VirtualKey num, nav; char a; };
static const KpDef keypad[] = {
    {SDL_SCANCODE_KP_0, VK_KP_0, VK_KP_INSERT, '0'}, {SDL_SCANCODE_KP_1, VK_KP_1, VK_KP_END, '1'},
    {SDL_SCANCODE_KP_2, VK_KP_2, VK_KP_DOWN, '2'}, {SDL_SCANCODE_KP_3, VK_KP_3, VK_KP_PAGEDOWN, '3'},
    {SDL_SCANCODE_KP_4, VK_KP_4, VK_KP_LEFT, '4'}, {SDL_SCANCODE_KP_5, VK_KP_5, VK_KP_CENTER, '5'},
    {SDL_SCANCODE_KP_6, VK_KP_6, VK_KP_RIGHT, '6'}, {SDL_SCANCODE_KP_7, VK_KP_7, VK_KP_HOME, '7'},
    {SDL_SCANCODE_KP_8, VK_KP_8, VK_KP_UP, '8'}, {SDL_SCANCODE_KP_9, VK_KP_9, VK_KP_PAGEUP, '9'},
    {SDL_SCANCODE_KP_PERIOD, VK_KP_PERIOD, VK_KP_DELETE, '.'},
};

static bool num_lock = true;
static VirtualKey pressed_as[SDL_NUM_SCANCODES];    // a key's virtual key when it went down (its release the same)

void pc_keyboard_event(int sc, bool down, bool shift, bool ctrl, bool alt, bool caps)
{
    VirtualKeyItem k;
    memset(&k, 0, sizeof k);
    k.down = down;
    k.CTRL = ctrl;
    k.LALT = alt;
    k.SHIFT = shift;
    k.CAPSLOCK = caps;
    k.NUMLOCK = num_lock;

    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) {
        const int i = sc - SDL_SCANCODE_A;
        const bool upper = shift != caps;
        k.vk = (VirtualKey)((upper ? VK_A : VK_a) + i);
        k.ASCII = (upper ? 'A' : 'a') + i;
    } else {
        bool found = false;
        for (const auto &d : keys)
            if (d.sc == sc) {
                k.vk = shift ? d.vk_shift : d.vk;
                k.ASCII = (uint8_t)(shift ? d.a_shift : d.a);
                found = true;
                break;
            }
        if (!found)
            for (const auto &d : keypad)
                if (d.sc == sc) {
                    k.vk = num_lock ? d.num : d.nav;
                    k.ASCII = num_lock ? d.a : 0;
                    found = true;
                    break;
                }
        if (!found) return;
    }
    if (sc >= 0 && sc < SDL_NUM_SCANCODES) {
        if (down) pressed_as[sc] = k.vk;
        else if (pressed_as[sc] != VK_NONE) { k.vk = pressed_as[sc]; pressed_as[sc] = VK_NONE; }
    }
    if (k.vk == VK_NUMLOCK && down) num_lock = !num_lock;
    if (ctrl && k.ASCII >= 'a' && k.ASCII <= 'z') k.ASCII -= 'a' - 1;

    lock_guard_t l(m);
    if (down) down_.insert(k.vk); else down_.erase(k.vk);
    if (queue_.size() < 64) queue_.push_back(k);
#ifndef QL_RP2350
    cv.notify_all();
#endif
}

bool Keyboard::virtualKeyAvailable()
{
#ifdef QL_RP2350
    rp_usb_poll();
#endif
    lock_guard_t l(m);
    return !queue_.empty();
}

bool Keyboard::getNextVirtualKey(VirtualKeyItem *item, int timeOutMS)
{
#ifdef QL_RP2350
    const uint64_t until = time_us_64() + (uint64_t)(timeOutMS < 0 ? 0 : timeOutMS) * 1000;
    rp_usb_poll();
    while (queue_.empty()) {
        if (timeOutMS >= 0 && time_us_64() >= until) return false;
        rp_usb_poll();
    }
#else
    unique_lock<mutex> l(m);
    auto ready = [] { return !queue_.empty(); };
    if (timeOutMS < 0) cv.wait(l, ready);
    else if (!cv.wait_for(l, chrono::milliseconds(timeOutMS), ready)) return false;
#endif
    *item = queue_.front();
    queue_.pop_front();
    return true;
}

VirtualKey Keyboard::getNextVirtualKey(bool *keyDown, int timeOutMS)
{
    VirtualKeyItem k;
    if (!getNextVirtualKey(&k, timeOutMS)) return VK_NONE;
    if (keyDown) *keyDown = k.down;
    return k.vk;
}

void Keyboard::injectVirtualKey(VirtualKey vk, bool keyDown, bool insert)
{
    VirtualKeyItem k;
    memset(&k, 0, sizeof k);
    k.vk = vk;
    k.down = keyDown;
    injectVirtualKey(k, insert);
}

void Keyboard::injectVirtualKey(VirtualKeyItem const &item, bool insert)
{
    lock_guard_t l(m);
    if (item.down) down_.insert(item.vk); else down_.erase(item.vk);
    if (insert) queue_.push_front(item); else queue_.push_back(item);
#ifndef QL_RP2350
    cv.notify_all();
#endif
}

bool Keyboard::isVKDown(VirtualKey vk)
{
    lock_guard_t l(m);
    return down_.count(vk) != 0;
}

void Keyboard::emptyVirtualKeyQueue()
{
    lock_guard_t l(m);
    queue_.clear();
}
