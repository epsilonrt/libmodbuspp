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

#include <thread>
#include "netlayer_p.h"

namespace Modbus {

  /*
   * Silence between two RTU frames.
   *
   * A slave detects the start of a frame by a silence of at least 3.5
   * characters (1.75 ms above 19200 bauds), but libmodbus sends its frames at
   * once: a request that follows the previous response too closely is ignored.
   * Only the missing part of the silence is waited for, just before sending.
   * Nothing is done in TCP, where NetLayer::Private::silence is zero.
   */
  class LineSilence {
    public:
      typedef std::chrono::steady_clock Clock;

      // To call just before sending
      static void wait (NetLayer & net) {
        const NetLayer::Private * d = net.d_ptr.get();

        if (d->silence > Clock::duration::zero()) {
          const Clock::time_point end = d->lastActivity + d->silence;

          while (Clock::now() < end) {
            std::this_thread::sleep_until (end);
          }
        }
      }

      // To call after receiving, even without success
      static void received (NetLayer & net) {

        net.d_ptr->lastActivity = Clock::now();
      }

      // To call after sending without waiting for a response: the system returns
      // before the bytes are on the line
      static void sent (NetLayer & net, int bytes) {

        if (bytes > 0) {
          net.d_ptr->lastActivity = Clock::now() + bytes * net.d_ptr->byteTime;
        }
      }
  };

  // Request followed by its response, during the life of the object
  class LineExchange {
    public:
      explicit LineExchange (NetLayer & n) : net (n) {
        LineSilence::wait (net);
      }
      ~LineExchange() {
        LineSilence::received (net);
      }
      LineExchange (const LineExchange &) = delete;
      LineExchange & operator= (const LineExchange &) = delete;

    private:
      NetLayer & net;
  };
}

/* ========================================================================== */
