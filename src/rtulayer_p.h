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

#include <memory>
#include <modbuspp/rtulayer.h>
#include "netlayer_p.h"
#include "rtsgpio_p.h"

namespace Modbus {

  class RtuLayer::Private  : public NetLayer::Private {

    public:
      Private (const std::string & port, const std::string & settings);
      ~Private();

      int gpioChip; // -1: RTS is not a GPIO line
      int gpioLine;
      std::unique_ptr<RtsGpio> gpio; // while the port is open
  };
}

/* ========================================================================== */
