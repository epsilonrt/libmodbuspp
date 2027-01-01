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
#include "rtsgpio_p.h"
#include <cerrno>
#include <stdexcept>
#include "config.h"

#if MODBUSPP_HAVE_GPIO
// GPIO character device, version 2 of its interface: Linux 5.10 or later
# include <cstring>
# include <fcntl.h>
# include <linux/gpio.h>
# include <sys/ioctl.h>
# include <unistd.h>

namespace Modbus {

  namespace {

    // Closes the chip, even if an exception is thrown
    struct Chip {
      explicit Chip (const std::string & path) : fd (::open (path.c_str(), O_RDWR | O_CLOEXEC)) {}
      ~Chip() {
        if (fd >= 0) {
          const int savedErrno = errno;

          ::close (fd);
          errno = savedErrno;
        }
      }
      Chip (const Chip &) = delete;
      Chip & operator= (const Chip &) = delete;
      const int fd;
    };

    // The names given by the kernel fill the whole array, or end with a zero
    template <size_t N>
    std::string toString (const char (&name)[N]) {

      return std::string (name, ::strnlen (name, N));
    }

    [[noreturn]] void fail (const std::string & what, int error) {
      std::string text = "Cannot use " + what + " for RTS: " + std::strerror (error);

      if (error == EACCES || error == EPERM) {

        text += ". Your user must be in the group of this file, often gpio";
      }
      else if (error == ENOENT) {

        text += ". The command gpiodetect gives the list of the chips";
      }
      else if (error == EBUSY || error == EINVAL) {

        text += ". This pin may have another function on this board, or be used by another program";
      }
      errno = error;
      throw std::runtime_error (text);
    }
  }

  // ---------------------------------------------------------------------------
  RtsGpio::RtsGpio (int chipNumber, int line, bool on) : fd (-1) {
    const std::string path = "/dev/gpiochip" + std::to_string (chipNumber);
    const Chip chip (path);

    if (chip.fd < 0) {

      fail (path, errno);
    }
    gpiochip_info chipInfo = gpiochip_info();
    if (::ioctl (chip.fd, GPIO_GET_CHIPINFO_IOCTL, &chipInfo) < 0) {

      fail (path, errno);
    }
    const unsigned offset = static_cast<unsigned> (line);
    if (offset >= chipInfo.lines) {

      errno = EINVAL;
      throw std::runtime_error ("Cannot use the line " + std::to_string (offset) + " of " + path +
                                " for RTS: its lines are 0 to " +
                                std::to_string (chipInfo.lines - 1));
    }
    const std::string what = "the line " + std::to_string (offset) + " of " + path;
    gpio_v2_line_info lineInfo = gpio_v2_line_info();
    lineInfo.offset = offset;
    if (::ioctl (chip.fd, GPIO_V2_GET_LINEINFO_IOCTL, &lineInfo) < 0) {

      fail (what, errno);
    }

    // The first level is given with the request: the driver never sends by mistake
    gpio_v2_line_request request = gpio_v2_line_request();
    request.offsets[0] = offset;
    request.num_lines = 1;
    std::strcpy (request.consumer, "modbuspp");
    request.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;
    request.config.num_attrs = 1;
    request.config.attrs[0].mask = 1;
    request.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
    request.config.attrs[0].attr.values = on ? 0 : 1;
    if (::ioctl (chip.fd, GPIO_V2_GET_LINE_IOCTL, &request) < 0) {
      const int error = errno;
      const std::string consumer = toString (lineInfo.consumer);

      fail (error == EBUSY && ! consumer.empty() ? what + ", used by " + consumer + "," : what, error);
    }
    fd = request.fd;

    text = "gpiochip" + std::to_string (chipNumber) + " [" + toString (chipInfo.label) +
           "] line " + std::to_string (offset);
    const std::string name = toString (lineInfo.name);
    if (! name.empty()) {

      text += " \"" + name + '"';
    }
  }

  // ---------------------------------------------------------------------------
  RtsGpio::~RtsGpio() {

    ::close (fd);
  }

  // ---------------------------------------------------------------------------
  void RtsGpio::set (bool on) {
    gpio_v2_line_values values = gpio_v2_line_values();

    values.mask = 1;
    values.bits = on ? 0 : 1;
    // Called during the transmission: the slave does not respond if it fails
    (void) ::ioctl (fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &values);
  }
}

#else

namespace Modbus {

  // ---------------------------------------------------------------------------
  RtsGpio::RtsGpio (int, int, bool) : fd (-1) {

    errno = ENOTSUP;
    throw std::runtime_error ("Cannot use a GPIO line for RTS: it needs Linux 5.10 or later");
  }

  RtsGpio::~RtsGpio() {}

  void RtsGpio::set (bool) {}
}
#endif

/* ========================================================================== */
