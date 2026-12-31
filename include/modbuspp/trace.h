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

#include <functional>
#include <string>

namespace Modbus {

  /**
   * @enum TraceLevel
   * @brief Kind of a trace message
   */
  enum TraceLevel {
    TraceDebug, ///< exchanged frames and other details of the debug mode
    TraceWarning, ///< something unusual, that does not prevent the device from working
    TraceError ///< an error
  };

  /**
   * @brief Function that receives the trace messages
   *
   * @param level kind of message
   * @param message one line of text, without the end of line
   */
  typedef std::function<void (TraceLevel level, const std::string & message)> TraceHandler;

  /**
   * @brief Send the trace messages of the library to a function
   *
   * For example to write them in a log file. By default, they are written on the
   * standard output (@b TraceDebug) and on the standard error. Most of them are
   * only produced by the devices in debug mode, see Device::setDebug().
   *
   * The function receives the messages of all the devices, from the threads that use
   * them: it may be called by several threads at the same time. It must not use a
   * device in debug mode, whose messages would call it again. Its exceptions are
   * ignored.
   *
   * @param handler the function, or @b nullptr to restore the default behavior. When
   * setTraceHandler() returns, another thread may still be running the previous one.
   */
  void setTraceHandler (TraceHandler handler);
}

/* ========================================================================== */
