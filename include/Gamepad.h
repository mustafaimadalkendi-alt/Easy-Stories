/*
 * Umfeld
 *
 * This file is part of the *Umfeld* library (https://codeberg.org/Umfeld/umfeld).
 * Copyright (c) 2025 Dennis P Paul.
 *
 * This library is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
 *
 * This library is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include <SDL3/SDL.h>

#include "UmfeldDefines.h"

/**
 * the following functions can be implemented as callbacks:
 * - `gamepad_button(int id, int button, bool down)` :: called when a gamepad button is pressed or released
 * - `gamepad_axis(int id, int axis, float value)` :: called when a gamepad axis is moved. the value is normalized to the range [-1.0, 1.0]
 * - `gamepad_event(const SDL_Event& event)` :: called for every gamepad event, including axis motion, button presses/releases, and device connection/disconnection. the event type can be used to distinguish between different event types.
 * - `gamepad_added(int id)` :: called when a gamepad is connected. the id is a consistent index that can be used to identify the gamepad in other callbacks. it is not the same as the SDL device id, which can change when gamepads are connected/disconnected. use `gamepad_get_native(int id)` to get the native SDL_Gamepad* if needed.
 * - `gamepad_removed(int id)` :: called when a gamepad is disconnected. the id is the same consistent index used in `gamepad_added` and other callbacks.
 */

namespace umfeld::subsystem {
    Subsystem*                enable_gamepads();
    void                      gamepad_handle_events_in_loop(bool events_in_loop);
    void                      gamepad_motion_event_cooldown(int milliseconds);
    std::vector<SDL_Gamepad*> gamepad_resync(bool print = true);
    void                      gamepad_print_debug(bool print_debug);
    SDL_Gamepad*              gamepad_get_native(int id);
    std::string               gamepad_get_name(int id);
    bool                      gamepad_rumble(int id, float low_frequency_rumble, float high_frequency_rumble, int duration_ms);
} // namespace umfeld::subsystem

void gamepad_button(int id, int button, bool down);
void gamepad_axis(int id, int axis, float value);
void gamepad_event(const SDL_Event& event);
void gamepad_added(int id);
void gamepad_removed(int id);

umfeld::Subsystem* umfeld_create_subsystem_gamepad();
