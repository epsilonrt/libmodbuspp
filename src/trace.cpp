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
#include "modbuspp-prefix.h"
#include "trace_p.h"
#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <mutex>
#include <vector>
#ifdef _WIN32
# include <windows.h>
#endif

namespace Modbus {

  namespace {

    // Never destroyed: a thread may still write a message at the end of the program
    std::mutex & handlerMutex() {
      static std::mutex * m = new std::mutex;

      return *m;
    }

    TraceHandler & currentHandler() {
      static TraceHandler * h = new TraceHandler;

      return *h;
    }

    // The caller may still need the reason of its error
    class ErrorSaver {
      public:
#ifdef _WIN32
        ErrorSaver() : code (errno), lastError (GetLastError()) {}
        ~ErrorSaver() {
          SetLastError (lastError); // also that of WSAGetLastError()
          errno = code;
        }
#else
        ErrorSaver() : code (errno) {}
        ~ErrorSaver() {
          errno = code;
        }
#endif

      private:
        const int code;
#ifdef _WIN32
        const DWORD lastError;
#endif
    };

    TraceHandler handler() {
      std::lock_guard<std::mutex> lock (handlerMutex());

      return currentHandler();
    }

    void callHandler (const TraceHandler & h, TraceLevel level, const std::string & line) {

      try {

        h (level, line);
      }
      catch (...) {
        // libmodbus is written in C: an exception cannot go through it
      }
    }

    // libmodbus writes a frame byte by byte: the line is sent once complete
    void traceC (TraceLevel level, const char * format, va_list args) {
      const ErrorSaver saver;
      const TraceHandler h = handler();

      if (h) {
        static thread_local std::string lines[2];
        std::string & line = lines[level == TraceDebug ? 0 : 1];
        va_list copy;

        va_copy (copy, args);
        const int size = vsnprintf (nullptr, 0, format, copy);
        va_end (copy);

        if (size > 0) {
          std::vector<char> buffer (size + 1);
          size_t end;

          vsnprintf (buffer.data(), buffer.size(), format, args);
          line.append (buffer.data(), size);
          while ( (end = line.find ('\n')) != std::string::npos) {
            const std::string complete = line.substr (0, end);

            line.erase (0, end + 1);
            callHandler (h, level, complete);
          }
        }
      }
      else {

        vfprintf (level == TraceDebug ? stdout : stderr, format, args);
      }
    }
  }

  // ---------------------------------------------------------------------------
  void setTraceHandler (TraceHandler h) {
    std::lock_guard<std::mutex> lock (handlerMutex());

    // the previous one is destroyed after the unlock, with the argument
    currentHandler().swap (h);
  }

  // ---------------------------------------------------------------------------
  void trace (TraceLevel level, const std::string & text) {
    const ErrorSaver saver;
    const TraceHandler h = handler();

    if (h) {
      size_t begin = 0, end;

      while ( (end = text.find ('\n', begin)) != std::string::npos) {

        callHandler (h, level, text.substr (begin, end - begin));
        begin = end + 1;
      }
      if (begin < text.size()) {

        callHandler (h, level, text.substr (begin));
      }
    }
    else {

      (level == TraceDebug ? std::cout : std::cerr) << text << std::endl;
    }
  }
}

// Called by libmodbus in place of printf(), fprintf() and perror(), see modbuspp-prefix.h
// -----------------------------------------------------------------------------
extern "C" int modbuspp_trace_printf (const char * format, ...) {
  va_list args;

  va_start (args, format);
  Modbus::traceC (Modbus::TraceDebug, format, args);
  va_end (args);
  return 0;
}

// -----------------------------------------------------------------------------
extern "C" int modbuspp_trace_fprintf (FILE * stream, const char * format, ...) {
  va_list args;

  va_start (args, format);
  Modbus::traceC (stream == stdout ? Modbus::TraceDebug : Modbus::TraceError, format, args);
  va_end (args);
  return 0;
}

// -----------------------------------------------------------------------------
extern "C" int modbuspp_trace_vfprintf (FILE * stream, const char * format, va_list args) {

  Modbus::traceC (stream == stdout ? Modbus::TraceDebug : Modbus::TraceError, format, args);
  return 0;
}

// -----------------------------------------------------------------------------
extern "C" void modbuspp_trace_perror (const char * what) {

  modbuspp_trace_fprintf (stderr, "%s: %s\n", what, strerror (errno));
}

/* ========================================================================== */
