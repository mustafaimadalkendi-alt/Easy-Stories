/*
 *  Umfeld
 *
 *  This file is part of the *Umfeld* library (https://github.com/dennisppaul/umfeld).
 *  Copyright (c) 2025 Dennis P Paul.
 *
 *  This library is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This library is distributed in the hope that it will be useful, but
 *  WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 *  General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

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

#include <thread>
#include <chrono>

#ifdef PSP
#include <pspuser.h>
#include <pspdebug.h>
#include <pspaudiolib.h>
#include <pspaudio.h>
#else
#define PSP_NUM_AUDIO_SAMPLES 44100
#endif

#include "Umfeld.h"
#include "Subsystems.h"
#include "SubsystemAudio.h"

namespace umfeld::subsystem {
    static PAudio*         audio_device        = nullptr;
    static constexpr int   sample_rate         = 44100;
    static constexpr int   output_channels     = 2;
    static constexpr int   input_channels      = 0;
    static constexpr int   audio_buffer_length = PSP_NUM_AUDIO_SAMPLES;
    static constexpr float scale_factor        = SHRT_MAX - 1.0f;
    float                  buffer[audio_buffer_length * output_channels];

    typedef struct {
        short l, r;
    } sample_t;


    void audioCallback(void* buf, unsigned int length, void* userdata) {
        audio_device->buffer_size   = length;
        audio_device->output_buffer = buffer;
        audio_device->input_buffer  = nullptr;
        acquire_audio_device_audio_buffer_samples(audio_device);

        const auto ubuf = static_cast<sample_t*>(buf);
        for (int i = 0; i < length; i++) {
            ubuf[i].l = static_cast<short>(scale_factor * buffer[0 + i * output_channels]);
            ubuf[i].r = static_cast<short>(scale_factor * buffer[1 + i * output_channels]);
        }
    }

    static bool init() {
#ifdef PSP
        pspAudioInit();
        pspAudioSetChannelCallback(0, audioCallback, nullptr);
#endif
        return true;
    }

    static void shutdown() {
        if (audio_device != nullptr) {
            delete audio_device;
            audio_device = nullptr;
        }
    }

    static const char* name() {
        return "PSP Audio";
    }

    static PAudio* create_audio(const AudioUnitInfo* device_info) {
        if (audio_device == nullptr) {
            // NOTE there are no custom device settings on PSP
            AudioUnitInfo _device_info;
            _device_info.is_interleaved  = true;
            _device_info.sample_rate     = sample_rate;
            _device_info.input_channels  = input_channels;
            _device_info.output_channels = output_channels;
            _device_info.buffer_size     = audio_buffer_length;
            _device_info.threaded        = true;
            audio_device                 = new PAudio{&_device_info};
        }
        return audio_device;
    }
} // namespace umfeld::subsystem

umfeld::SubsystemAudio* umfeld_create_subsystem_audio_psp() {
    auto* audio         = new umfeld::SubsystemAudio{};
    audio->init         = umfeld::subsystem::init;
    audio->shutdown     = umfeld::subsystem::shutdown;
    audio->name         = umfeld::subsystem::name;
    audio->create_audio = umfeld::subsystem::create_audio;
    return audio;
}
