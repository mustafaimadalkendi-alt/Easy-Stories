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

#include <SDL3/SDL.h>

#include "UmfeldDefines.h"
#include "Umfeld.h"
#include "UmfeldCallbacks.h"
#include "Gamepad.h"

// TODO keep list of connected gamepads with consistent indices
// TODO add more features like `SDL_GetGamepadProperties`, `SDL_RumbleGamepad`, `SDL_SetGamepadLED`, etc.

namespace umfeld::subsystem {

    static const char* name();

    Subsystem* enable_gamepads() {
        console(format_label("created subsystem graphics"), name());
        Subsystem* subsystem = umfeld_create_subsystem_gamepad();
        add_subsystem(subsystem);
        return subsystem;
    }

    static bool                      _handle_events_in_loop = true;
    static int                       _motion_event_cooldown = 0;
    static bool                      _print_debug           = false;
    static std::vector<SDL_Gamepad*> _gamepads;

    void gamepad_handle_events_in_loop(const bool events_in_loop) {
        _handle_events_in_loop = events_in_loop;
    }

    void gamepad_motion_event_cooldown(const int milliseconds) {
        _motion_event_cooldown = milliseconds;
    }

    std::vector<SDL_Gamepad*> gamepad_resync(const bool print) {
        // TODO sync with existing _gamepads list?
        _gamepads.clear();
        int                   num_gamepads = 0;
        const SDL_JoystickID* gamepads     = SDL_GetGamepads(&num_gamepads);
        if (print) {
            if (num_gamepads > 0) {
                console(umfeld::format_label("number of gamepads connected"), num_gamepads);
                for (int i = 0; i < num_gamepads; ++i) {
                    SDL_Gamepad* gamepad = SDL_GetGamepadFromID(gamepads[i]);
                    if (gamepad) {
                        _gamepads.push_back(gamepad);
                        console(format_label(""), "[", i, "] Gamepad #", gamepads[i], " '", SDL_GetGamepadName(gamepad));
                    } else {
                        console(format_label(""), "[", i, "] Gamepad #", gamepads[i], " not valid");
                    }
                }
            } else {
                console("No gamepads connected");
            }
        }
        std::vector<SDL_Gamepad*> gamepads_list;
        gamepads_list.reserve(num_gamepads);
        for (int i = 0; i < num_gamepads; ++i) {
            gamepads_list.push_back(SDL_GetGamepadFromID(gamepads[i]));
        }
        return gamepads_list;
    }

    void gamepad_print_debug(const bool print_debug) {
        _print_debug = print_debug;
    }

    SDL_Gamepad* gamepad_get_native(const int id) {
        return (id >= 0 && id < static_cast<int>(_gamepads.size())) ? _gamepads[id] : nullptr;
    }

    std::string gamepad_get_name(const int id) {
        SDL_Gamepad* _gamepad = gamepad_get_native(id);
        if (_gamepad != nullptr) {
            return std::string(SDL_GetGamepadName(_gamepad));
        } else {
            return std::string();
        }
    }

    bool gamepad_rumble(const int id, const float low_frequency_rumble, const float high_frequency_rumble, const int duration_ms) {
        SDL_Gamepad* _gamepad = gamepad_get_native(id);
        if (_gamepad != nullptr) {
            const Uint16 low_rumble  = static_cast<Uint16>(low_frequency_rumble * static_cast<float>(0xFFFF));
            const Uint16 high_rumble = static_cast<Uint16>(high_frequency_rumble * static_cast<float>(0xFFFF));
            if (SDL_RumbleGamepad(_gamepad, low_rumble, high_rumble, duration_ms) == 0) {
                return true;
            } else {
                if (_print_debug) {
                    error("Gamepad ID: ", id, " error starting rumble: ", SDL_GetError());
                }
            }
        } else {
            if (_print_debug) {
                error("Gamepad ID: ", id, " not valid for rumble");
            }
        }
        return false;
    }

    static void handle_event(const SDL_Event& event) {
        switch (event.type) {
            case SDL_EVENT_GAMEPAD_AXIS_MOTION:
                /**< Gamepad axis motion */
                {
                    static Uint64 axis_motion_cooldown_time = 0; /* these are spammy, only show every X milliseconds. */
                    const Uint64  now                       = SDL_GetTicks();
                    if (axis_motion_cooldown_time <= 0 || now >= axis_motion_cooldown_time) {
                        const SDL_JoystickID which = event.gaxis.which;
                        axis_motion_cooldown_time  = now + _motion_event_cooldown;
                        const float axis_value_f   = static_cast<float>(event.gaxis.value) / 32767.0f;
                        if (_print_debug) {
                            console("Gamepad #", which, " axis: ", static_cast<int>(event.gaxis.axis), " : ", axis_value_f);
                        }
                        gamepad_axis(which, event.gaxis.axis, axis_value_f);
                    }
                }
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                /**< Gamepad button pressed */
            case SDL_EVENT_GAMEPAD_BUTTON_UP:
                /**< Gamepad button released */
                {
                    const SDL_JoystickID which = event.gbutton.which;
                    if (_print_debug) {
                        console("Gamepad #", which, " button: ", static_cast<int>(event.gbutton.button), ": ", event.gbutton.down ? "PRESSED" : "RELEASED");
                    }
                    gamepad_button(which, event.gbutton.button, event.gbutton.down);
                }
                break;
            case SDL_EVENT_GAMEPAD_ADDED:
                /**< A new gamepad has been inserted into the system */
                {
                    const SDL_JoystickID which   = event.gdevice.which;
                    SDL_Gamepad*         gamepad = SDL_OpenGamepad(which);
                    if (gamepad) {
                        _gamepads.push_back(gamepad);
                        const int umfeld_id = static_cast<int>(_gamepads.size() - 1);
                        gamepad_added(umfeld_id);
                        if (_print_debug) {
                            console("Gamepad ID: ", umfeld_id, " '", SDL_GetGamepadName(gamepad), "' added. SDL DEVICE ID: ", static_cast<int>(which));
                        }
                    } else {
                        if (_print_debug) {
                            console("Gamepad SDL DEVICE ID: ", static_cast<int>(which), " added, but not opened: %s", SDL_GetError());
                        }
                    }
                }
                break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                /**< A gamepad has been removed */
                {
                    const SDL_JoystickID which   = event.gdevice.which;
                    SDL_Gamepad*         gamepad = SDL_GetGamepadFromID(which);
                    if (gamepad) {
                        int umfeld_id = GAMEPAD_NOT_CONNECTED;
                        // TODO find umfeld_id from std::vector _gamepads
                        for (size_t i = 0; i < _gamepads.size(); ++i) {
                            if (_gamepads[i] == gamepad) {
                                umfeld_id    = static_cast<int>(i);
                                _gamepads[i] = nullptr;
                                break;
                            }
                        }
                        SDL_CloseGamepad(gamepad);

                        if (umfeld_id != GAMEPAD_NOT_CONNECTED) {
                            gamepad_removed(umfeld_id);
                            if (_print_debug) {
                                console("Gamepad '", SDL_GetGamepadName(gamepad), "' removed. SDL DEVICE ID: ", static_cast<int>(which));
                            }
                        } else {
                            if (_print_debug) {
                                console("Gamepad ID: ", umfeld_id, " '", SDL_GetGamepadName(gamepad), "' removed. SDL DEVICE ID: ", static_cast<int>(which));
                            }
                        }
                    } else {
                        if (_print_debug) {
                            console("Gamepad SDL DEVICE ID: ", static_cast<int>(which), " removed, but was not valid: %s", SDL_GetError());
                        }
                    }
                }
                break;
            case SDL_EVENT_GAMEPAD_REMAPPED:
                /**< The gamepad mapping was updated */
                if (_print_debug) {
                    console(event.gdevice.which, " SDL_EVENT_GAMEPAD_REMAPPED");
                }
                break;
            case SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN:
                /**< Gamepad touchpad was touched */
                if (_print_debug) {
                    console(event.gdevice.which, " SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN");
                }
                break;
            case SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION:
                /**< Gamepad touchpad finger was moved */
                if (_print_debug) {
                    console(event.gdevice.which, " SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION");
                }
                break;
            case SDL_EVENT_GAMEPAD_TOUCHPAD_UP:
                /**< Gamepad touchpad finger was lifted */
                if (_print_debug) {
                    console(event.gdevice.which, " SDL_EVENT_GAMEPAD_TOUCHPAD_UP");
                }
                break;
            case SDL_EVENT_GAMEPAD_SENSOR_UPDATE:
                /**< Gamepad sensor was updated */
                if (_print_debug) {
                    console(event.gdevice.which, " SDL_EVENT_GAMEPAD_SENSOR_UPDATE");
                }
                break;
            case SDL_EVENT_GAMEPAD_UPDATE_COMPLETE:
                /**< Gamepad update is complete */
                if (_print_debug) {
                    console(event.gdevice.which, " SDL_EVENT_GAMEPAD_UPDATE_COMPLETE");
                }
                break;
            case SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED:
                /**< Gamepad Steam handle has changed */
                if (_print_debug) {
                    console(event.gdevice.which, " SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED");
                }
                break;
            default: break;
        }
    }

    static void shutdown() {}

    static void set_flags(uint32_t& subsystem_flags) {
        subsystem_flags |= SDL_INIT_GAMEPAD;
        // subsystem_flags |= SDL_INIT_HAPTIC;
        // TODO try haptic subsystem
        //      see https://wiki.libsdl.org/SDL3/CategoryHaptic
        //
        // #include "SDL3/SDL_haptic.h"
        //
        // SDL_InitSubSystem(SDL_INIT_HAPTIC);
        //
        // SDL_Gamepad*  gp     = gamepad_get_native(index);
        // SDL_Joystick* js     = SDL_GetGamepadJoystick(gp);
        // SDL_Haptic*   haptic = SDL_OpenHapticFromJoystick(js);
        // ...
    }

    static bool is_hid_event(const SDL_Event* event) {
        return event->type == SDL_EVENT_GAMEPAD_AXIS_MOTION ||
               event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
               event->type == SDL_EVENT_GAMEPAD_BUTTON_UP ||
               event->type == SDL_EVENT_GAMEPAD_ADDED ||
               event->type == SDL_EVENT_GAMEPAD_REMOVED ||
               event->type == SDL_EVENT_GAMEPAD_REMAPPED ||
               event->type == SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN ||
               event->type == SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION ||
               event->type == SDL_EVENT_GAMEPAD_TOUCHPAD_UP ||
               event->type == SDL_EVENT_GAMEPAD_SENSOR_UPDATE ||
               event->type == SDL_EVENT_GAMEPAD_UPDATE_COMPLETE ||
               event->type == SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED;
    }

    // ReSharper disable once CppParameterMayBeConstPtrOrRef
    static void event(SDL_Event* event) {
        if (is_hid_event(event)) {
            if (!_handle_events_in_loop) {
                handle_event(*event);
            }
        }
    }

    // ReSharper disable once CppParameterMayBeConstPtrOrRef
    static void event_in_update_loop(SDL_Event* event) {
        if (is_hid_event(event)) {
            if (_handle_events_in_loop) {
                handle_event(*event);
            }
        }
    }

    static const char* name() {
        return "Gamepad ( Nintendo Switch Joy-Con, XBox One, ... )";
    }

    static bool hint(const uint16_t property) {
        if (property == ENABLE_HANDHELD_GAMEPAD_FIX) {
            console("Disabling HIDAPI driver to fix handheld gamepads ( R36S, Anbernic RG351P, ... )");
            SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
            return true;
        }
        if (property == DISABLE_HANDHELD_GAMEPAD_FIX) {
            console("Enabling HIDAPI driver");
            SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "1");
            return true;
        }
        return false;
    }
} // namespace umfeld::subsystem

UMFELD_FUNC_WEAK void gamepad_button(const int id, const int button, const bool down) {
    if (umfeld::subsystem::_print_debug) {
        umfeld::console("gamepad button", id, " : ", button, " : ", down ? "PRESSED" : "RELEASED");
    }
}

UMFELD_FUNC_WEAK void gamepad_axis(const int id, const int axis, const float value) {
    if (umfeld::subsystem::_print_debug) {
        umfeld::console("gamepad axis  ", id, " : ", axis, " : ", value);
    }
}

UMFELD_FUNC_WEAK void gamepad_event(const SDL_Event& event) {
    if (umfeld::subsystem::_print_debug) {
        umfeld::console("gamepad event ", event.type);
    }
}

UMFELD_FUNC_WEAK void gamepad_added(const int id) {
    if (umfeld::subsystem::_print_debug) {
        umfeld::console("gamepad added ", id);
    }
}

UMFELD_FUNC_WEAK void gamepad_removed(const int id) {
    if (umfeld::subsystem::_print_debug) {
        umfeld::console("gamepad removed ", id);
    }
}

umfeld::Subsystem* umfeld_create_subsystem_gamepad() {
    auto* libraries                 = new umfeld::Subsystem{};
    libraries->shutdown             = umfeld::subsystem::shutdown;
    libraries->set_flags            = umfeld::subsystem::set_flags;
    libraries->event                = umfeld::subsystem::event;
    libraries->event_in_update_loop = umfeld::subsystem::event_in_update_loop;
    libraries->name                 = umfeld::subsystem::name;
    libraries->hint                 = umfeld::subsystem::hint;
    return libraries;
}
