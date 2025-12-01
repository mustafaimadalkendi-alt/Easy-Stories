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

#include "OSC.h"

void OSC::invoke_callback(const osc::ReceivedMessage& msg) const {
    OscMessage msg_(msg.AddressPattern());
    auto       arg = msg.ArgumentsBegin();
    while (arg != msg.ArgumentsEnd()) {
        if (arg->IsFloat()) {
            msg_.container.push_back(OscPayloadFragment(arg->AsFloat()));
        } else if (arg->IsInt32()) {
            msg_.container.push_back(OscPayloadFragment(arg->AsInt32()));
        } else if (arg->IsString()) {
            msg_.container.push_back(OscPayloadFragment(arg->AsString()));
        } else if (arg->IsBool()) {
            msg_.container.push_back(OscPayloadFragment(arg->AsBool()));
        } else {
            std::cerr << "+++ OSC error: unsupported type '" << arg->TypeTag() << "'" << std::endl;
        }
        // TODO add more types
        ++arg;
    }

    umfeld::run_osc_event_callback(msg_);

    if (fInstance != nullptr) {
        // std::cerr << "+++ OSC error: no callback instance" << std::endl;
        msg_.set_type_tag(msg.TypeTags());
        (fInstance->*callback_)(msg_);
        /* also send native message … for debugging */
        (fInstance->*callback_native)(msg);
    }
}