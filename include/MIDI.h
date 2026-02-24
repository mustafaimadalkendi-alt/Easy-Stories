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

#ifndef DISABLE_MIDI

#include <portmidi.h>
#include <vector>
#include <thread>
#include <atomic>
#include <string>

#include "Umfeld.h"

#define PORTMIDI_BUFFER_SIZE 1024

void midi_message(const std::vector<unsigned char>& message);
void note_off(int channel, int note);
void note_on(int channel, int note, int velocity);
void control_change(int channel, int control, int value);
void program_change(int channel, int program);
void pitch_bend(int channel, int value);
void sys_ex(const std::vector<unsigned char>& message);

namespace umfeld {
    inline void (*midi_callback_midi_message)(const std::vector<unsigned char>&) = midi_message;
    inline void (*midi_callback_note_off)(int, int)                              = note_off;
    inline void (*midi_callback_note_on)(int, int, int)                          = note_on;
    inline void (*midi_callback_control_change)(int, int, int)                   = control_change;
    inline void (*midi_callback_program_change)(int, int)                        = program_change;
    inline void (*midi_callback_pitch_bend)(int, int)                            = pitch_bend;
    inline void (*midi_callback_sys_ex)(const std::vector<unsigned char>&)       = sys_ex;
    // inline void (*midi_callback_aftertouch)(int, int)                       = nullptr;
    // inline void (*midi_callback_poly_aftertouch)(int, int, int)             = nullptr;

    class MIDIListener {
    public:
        virtual ~MIDIListener() = default;
        virtual void midi_message(const std::vector<unsigned char>& message) {}
        virtual void note_off(int channel, int note) {}
        virtual void note_on(int channel, int note, int velocity) {}
        virtual void control_change(int channel, int control, int value) {}
        virtual void program_change(int channel, int program) {}
        virtual void pitch_bend(int channel, int value) {}
        virtual void sys_ex(const std::vector<unsigned char>& message) {}
        //    virtual void aftertouch(int channel, int pressure) {}
        //    virtual void poly_aftertouch(int channel, int note, int pressure) {}
    };

    class MIDI {
    public:
        enum Commands {
            NOTE_OFF         = 0x80,
            NOTE_ON          = 0x90,
            POLY_PRESSURE    = 0xA0,
            CONTROL_CHANGE   = 0xB0,
            PROGRAM_CHANGE   = 0xC0,
            CHANNEL_PRESSURE = 0xD0,
            PITCH_BEND       = 0xE0,
            SYSEX_START      = 0xF0,
            SYSEX_END        = 0xF7
        };

        enum Channel {
            CHANNEL_1 = 0,
            CHANNEL_2 = 1,
            CHANNEL_3 = 2,
            CHANNEL_4 = 3,
            CHANNEL_5 = 4,
            CHANNEL_6 = 5,
            CHANNEL_7 = 6,
            CHANNEL_8 = 7
        };

        MIDI() : midiIn(nullptr), midiOut(nullptr), listener_instance(nullptr), running(false) {
            const PmError err = Pm_Initialize();
            if (err != pmNoError) {
                error("+++ PortMidi initialization error: ", Pm_GetErrorText(err));
            }
        }

        ~MIDI() {
            stop_polling();
            if (midiIn != nullptr) {
                Pm_Close(midiIn);
            }
            if (midiOut != nullptr) {
                Pm_Close(midiOut);
            }
            Pm_Terminate();
        }

        static void print_available_ports() {
            const int deviceCount = Pm_CountDevices();

            console("+++ MIDI input ports");
            for (int i = 0; i < deviceCount; i++) {
                const PmDeviceInfo* info = Pm_GetDeviceInfo(i);
                if (info != nullptr && info->input) {
                    console("+++\t", i, ":\t", info->name, " (", info->interf, ")");
                }
            }
            console("+++ ");

            console("+++ MIDI output ports");
            for (int i = 0; i < deviceCount; i++) {
                const PmDeviceInfo* info = Pm_GetDeviceInfo(i);
                if (info != nullptr && info->output) {
                    console("+++\t", i, ":\t", info->name, " (", info->interf, ")");
                }
            }
        }

        void open_input_port(const unsigned int port = 0) {
            const int deviceCount = Pm_CountDevices();
            if (static_cast<int>(port) >= deviceCount) {
                error("+++ MIDI error: port ", port, " not available");
                return;
            }

            const PmDeviceInfo* info = Pm_GetDeviceInfo(static_cast<int>(port));
            if (info == nullptr || !info->input) {
                error("+++ MIDI error: port ", port, " is not an input port");
                return;
            }

            const PmError err = Pm_OpenInput(&midiIn, static_cast<int>(port), nullptr, PORTMIDI_BUFFER_SIZE, nullptr, nullptr);
            if (err != pmNoError) {
                error("+++ MIDI error opening input: ", Pm_GetErrorText(err));
                midiIn = nullptr;
                return;
            }

            start_polling();
        }

        void open_output_port(const unsigned int port = 0) {
            const int deviceCount = Pm_CountDevices();
            if (static_cast<int>(port) >= deviceCount) {
                error("+++ MIDI error: port ", port, " not available");
                return;
            }

            const PmDeviceInfo* info = Pm_GetDeviceInfo(static_cast<int>(port));
            if (info == nullptr || !info->output) {
                error("+++ MIDI error: port ", port, " is not an output port");
                return;
            }

            const PmError err = Pm_OpenOutput(&midiOut, static_cast<int>(port), nullptr, PORTMIDI_BUFFER_SIZE, nullptr, nullptr, 0);
            if (err != pmNoError) {
                error("+++ MIDI error opening output: ", Pm_GetErrorText(err));
                midiOut = nullptr;
            }
        }

        void open_input_port(const std::string& portName) {
            const int portNumber = find_port(portName, true);
            if (portNumber >= 0) {
                open_input_port(static_cast<unsigned int>(portNumber));
            }
        }

        void open_output_port(const std::string& portName) {
            const int portNumber = find_port(portName, false);
            if (portNumber >= 0) {
                open_output_port(static_cast<unsigned int>(portNumber));
            }
        }

        [[nodiscard]] static int find_port(const std::string& portName, const bool isInput) {
            const int deviceCount = Pm_CountDevices();

            for (int i = 0; i < deviceCount; ++i) {
                const PmDeviceInfo* info = Pm_GetDeviceInfo(i);
                if (info != nullptr) {
                    if ((isInput && info->input) || (!isInput && info->output)) {
                        if (std::string(info->name) == portName) {
                            return i;
                        }
                    }
                }
            }

            error("+++ port '", portName, "' not found. using default port.");
            return isInput ? Pm_GetDefaultInputDeviceID() : Pm_GetDefaultOutputDeviceID();
        }

        void note_off(const int channel, const int note) const {
            if (midiOut == nullptr) {
                return;
            }
            const PmMessage msg = Pm_Message(NOTE_OFF + channel, note, 0);
            Pm_WriteShort(midiOut, 0, msg);
        }

        void note_on(const int channel, const int note, const int velocity) const {
            if (midiOut == nullptr) {
                return;
            }
            const PmMessage msg = Pm_Message(NOTE_ON + channel, note, velocity);
            Pm_WriteShort(midiOut, 0, msg);
        }

        void control_change(const int channel, const int control, const int value) const {
            if (midiOut == nullptr) {
                return;
            }
            const PmMessage msg = Pm_Message(CONTROL_CHANGE + channel, control, value);
            Pm_WriteShort(midiOut, 0, msg);
        }

        void program_change(const int channel, const int program) const {
            if (midiOut == nullptr) {
                return;
            }
            const PmMessage msg = Pm_Message(PROGRAM_CHANGE + channel, program, 0);
            Pm_WriteShort(midiOut, 0, msg);
        }

        void pitch_bend(const int channel, const int value) const {
            if (midiOut == nullptr) {
                return;
            }
            // Pitch bend value is a 14-bit value (0 to 16383).
            // It is split into two 7-bit values: MSB and LSB.
            const int       lsb = value & 0x7F;
            const int       msb = (value >> 7) & 0x7F;
            const PmMessage msg = Pm_Message(PITCH_BEND + channel, lsb, msb);
            Pm_WriteShort(midiOut, 0, msg);
        }

        void channel_pressure(const int channel, const int pressure) const {
            if (midiOut == nullptr) {
                return;
            }
            const PmMessage msg = Pm_Message(CHANNEL_PRESSURE + channel, pressure, 0);
            Pm_WriteShort(midiOut, 0, msg);
        }

        void sys_ex(const std::vector<unsigned char>& data) const {
            if (midiOut == nullptr) {
                return;
            }
            std::vector<unsigned char> message;
            message.push_back(SYSEX_START); // Start of SysEx
            message.insert(message.end(), data.begin(), data.end());
            message.push_back(SYSEX_END); // End of SysEx
            Pm_WriteSysEx(midiOut, 0, message.data());
        }

        void callback(MIDIListener* instance) {
            listener_instance = instance;
        }

        /**
         * manually poll for MIDI input events. use this when automatic polling is stopped.
         * call this method regularly (e.g., in main loop) to process incoming MIDI messages.
         */
        void update() {
            if (midiIn == nullptr) {
                return;
            }
            PmEvent buffer[PORTMIDI_BUFFER_SIZE];
            while (Pm_Poll(midiIn)) {
                const int numEvents = Pm_Read(midiIn, buffer, PORTMIDI_BUFFER_SIZE);
                for (int i = 0; i < numEvents; ++i) {
                    process_midi_event(buffer[i]);
                }
            }
        }

    private:
        PortMidiStream*   midiIn;
        PortMidiStream*   midiOut;
        MIDIListener*     listener_instance;
        std::thread       polling_thread;
        std::atomic<bool> running;

        void start_polling() {
            if (running) {
                return;
            }
            running        = true;
            polling_thread = std::thread(&MIDI::poll_midi_input, this);
        }

        void stop_polling() {
            running = false;
            if (polling_thread.joinable()) {
                polling_thread.join();
            }
        }

        void poll_midi_input() {
            PmEvent buffer[PORTMIDI_BUFFER_SIZE];

            while (running) {
                if (midiIn != nullptr && Pm_Poll(midiIn)) {
                    const int numEvents = Pm_Read(midiIn, buffer, PORTMIDI_BUFFER_SIZE);
                    for (int i = 0; i < numEvents; ++i) {
                        process_midi_event(buffer[i]);
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        void process_midi_event(const PmEvent& event) {
            const int status = Pm_MessageStatus(event.message);
            const int data1  = Pm_MessageData1(event.message);
            const int data2  = Pm_MessageData2(event.message);

            // Create message vector for callbacks
            std::vector<unsigned char> message;
            message.push_back(static_cast<unsigned char>(status));
            message.push_back(static_cast<unsigned char>(data1));
            message.push_back(static_cast<unsigned char>(data2));

            invoke_callback(message);
        }

        void invoke_callback(const std::vector<unsigned char>& _message) {
            if (_message.size() < 2) {
                error("+++ MIDI error: malformed message ( < 2 )");
                return;
            }

            const int status  = _message[0];
            const int channel = status & 0x0F;
            const int command = status & 0xF0;

            switch (command) {
                case NOTE_OFF: {
                    if (_message.size() >= 2) {
                        if (listener_instance != nullptr) {
                            (listener_instance->*&MIDIListener::note_off)(channel,
                                                                          static_cast<int>(_message[1]));
                        }
                        if (midi_callback_note_off != nullptr) {
                            midi_callback_note_off(channel, _message[1]);
                        }
                    }
                } break;
                case NOTE_ON: {
                    if (_message.size() >= 3) {
                        if (listener_instance != nullptr) {
                            (listener_instance->*&MIDIListener::note_on)(channel,
                                                                         static_cast<int>(_message[1]),
                                                                         static_cast<int>(_message[2]));
                        }
                        if (midi_callback_note_on != nullptr) {
                            midi_callback_note_on(channel, _message[1], _message[2]);
                        }
                    }
                } break;
                case CONTROL_CHANGE: {
                    if (_message.size() >= 3) {
                        if (listener_instance != nullptr) {
                            (listener_instance->*&MIDIListener::control_change)(channel,
                                                                                static_cast<int>(_message[1]),
                                                                                static_cast<int>(_message[2]));
                        }
                        if (midi_callback_control_change != nullptr) {
                            midi_callback_control_change(channel, _message[1], _message[2]);
                        }
                    }
                } break;
                case PROGRAM_CHANGE: {
                    if (_message.size() >= 2) {
                        if (listener_instance != nullptr) {
                            (listener_instance->*&MIDIListener::program_change)(channel,
                                                                                static_cast<int>(_message[1]));
                        }
                        if (midi_callback_program_change != nullptr) {
                            midi_callback_program_change(channel, _message[1]);
                        }
                    }
                } break;
                case PITCH_BEND: {
                    if (_message.size() >= 3) {
                        if (listener_instance != nullptr) {
                            const int value = static_cast<int>(_message[2]) << 7 | static_cast<int>(_message[1]);
                            (listener_instance->*&MIDIListener::pitch_bend)(channel,
                                                                            value);
                        }
                        if (midi_callback_pitch_bend != nullptr) {
                            midi_callback_pitch_bend(channel, static_cast<int>(_message[2]) << 7 | static_cast<int>(_message[1]));
                        }
                    }
                } break;
                default:
                    break;
            }

            if (_message[0] == SYSEX_START) { // SysEx
                if (listener_instance != nullptr) {
                    (listener_instance->*&MIDIListener::sys_ex)(_message);
                }
                if (midi_callback_sys_ex != nullptr) {
                    midi_callback_sys_ex(_message);
                }
                return;
            }

            /* also send native message … for debugging */
            if (listener_instance != nullptr) {
                (listener_instance->*&MIDIListener::midi_message)(_message);
            }
            if (midi_callback_midi_message != nullptr) {
                midi_callback_midi_message(_message);
            }
        }
    };
}; // namespace umfeld

#endif // DISABLE_MIDI