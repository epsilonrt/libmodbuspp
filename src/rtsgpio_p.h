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

#include <string>

namespace Modbus {

  // Direction of a RS485 driver given by a GPIO line of Linux (/dev/gpiochipN), without
  // root privileges. The line has the levels of a RTS signal, which is active low.
  class RtsGpio {

    public:
      // Takes the line, with RTS off (high level) or on (low level).
      // Throws a std::runtime_error, and sets errno.
      RtsGpio (int chip, int line, bool on);
      ~RtsGpio();
      RtsGpio (const RtsGpio &) = delete;
      RtsGpio & operator= (const RtsGpio &) = delete;

      void set (bool on);

      // The line, with the names given by the system
      const std::string & description() const {
        return text;
      }

    private:
      int fd;
      std::string text;
  };
}

/* ========================================================================== */
