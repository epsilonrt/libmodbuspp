/* Copyright © 2018-2026 Pascal JEAN, All rights reserved.
 * This file is part of the libmodbuspp Library.
 *
 * The libmodbuspp Library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * The libmodbuspp Library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with the libmodbuspp Library; if not, see <http://www.gnu.org/licenses/>.
 */
#pragma once

#include <chrono>
#include <modbuspp/netlayer.h>

namespace Modbus {

  class NetLayer::Private {
    public:
      Private (Net n, const std::string & c, const std::string & s, uint16_t m) :
        ctx (0), net (n), connection (c), settings (s), maxAduLength (m),
        silence (0), byteTime (0) {}
      virtual ~Private() {
        modbus_free (ctx);
      }

      modbus_t * ctx;
      Net net;
      std::string connection;
      std::string settings;
      uint16_t maxAduLength;
      // Used by LineSilence
      std::chrono::microseconds silence; // zero if the layer needs none
      std::chrono::microseconds byteTime;
      std::chrono::steady_clock::time_point lastActivity;
  };
}

/* ========================================================================== */
