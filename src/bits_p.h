/* Copyright © 2026 Pascal JEAN, All rights reserved.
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

#include <cstdint>

namespace Modbus {

  // libmodbus stores each bit in a uint8_t. A bool cannot be accessed as a uint8_t:
  // its size is not always 1, it is 4 on macOS for PowerPC.

  // ---------------------------------------------------------------------------
  inline void bitsToBools (bool * dest, const uint8_t * src, int nb) {

    for (int i = 0; i < nb; i++) {

      dest[i] = src[i] != 0;
    }
  }

  // ---------------------------------------------------------------------------
  inline void boolsToBits (uint8_t * dest, const bool * src, int nb) {

    for (int i = 0; i < nb; i++) {

      dest[i] = src[i] ? 1 : 0;
    }
  }
}

/* ========================================================================== */
