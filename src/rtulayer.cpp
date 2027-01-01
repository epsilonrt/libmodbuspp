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
#include <modbuspp/message.h>
#include "rtulayer_p.h"
#include "config.h"
#include <algorithm>
#include <map>
#include <mutex>
#include <stdexcept>

namespace Modbus {

  namespace rtu {

    // -------------------------------------------------------------------------
    // The function of libmodbus has no parameter for the data of the user: finds the
    // function object from the context
    class RtsCallbacks {
      public:
        typedef std::function<void (bool)> Callback;

        // Never destroyed: a device may be destroyed after it, at the end of the program
        static RtsCallbacks & instance() {
          static RtsCallbacks * callbacks = new RtsCallbacks;

          return *callbacks;
        }
        void set (modbus_t * ctx, Callback callback) {
          std::lock_guard<std::mutex> lock (mutex);

          map[ctx].swap (callback);
        }
        void remove (modbus_t * ctx) {
          Callback callback; // destroyed after the unlock
          std::lock_guard<std::mutex> lock (mutex);
          const auto it = map.find (ctx);

          if (it != map.end()) {

            callback.swap (it->second);
            map.erase (it);
          }
        }
        Callback get (modbus_t * ctx) {
          std::lock_guard<std::mutex> lock (mutex);
          const auto it = map.find (ctx);

          return it != map.end() ? it->second : Callback();
        }

      private:
        std::mutex mutex;
        std::map<modbus_t *, Callback> map;
    };

    // -------------------------------------------------------------------------
    static void callRts (modbus_t * ctx, int on) {
      const int savedErrno = errno;

      try {
        const RtsCallbacks::Callback callback = RtsCallbacks::instance().get (ctx);

        if (callback) {

          callback (on != 0);
        }
      }
      catch (...) {
        // libmodbus is written in C: an exception cannot go through it
      }
      errno = savedErrno;
    }

    // -------------------------------------------------------------------------
    const uint8_t CrcHiTable[] = {
      0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
      0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
      0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
      0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
      0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1,
      0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
      0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1,
      0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
      0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
      0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40,
      0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1,
      0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
      0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
      0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40,
      0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
      0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
      0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
      0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
      0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
      0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
      0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
      0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40,
      0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1,
      0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
      0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
      0x80, 0x41, 0x00, 0xC1, 0x81, 0x40
    };

    // -------------------------------------------------------------------------
    const uint8_t CrcLoTable[] = {
      0x00, 0xC0, 0xC1, 0x01, 0xC3, 0x03, 0x02, 0xC2, 0xC6, 0x06,
      0x07, 0xC7, 0x05, 0xC5, 0xC4, 0x04, 0xCC, 0x0C, 0x0D, 0xCD,
      0x0F, 0xCF, 0xCE, 0x0E, 0x0A, 0xCA, 0xCB, 0x0B, 0xC9, 0x09,
      0x08, 0xC8, 0xD8, 0x18, 0x19, 0xD9, 0x1B, 0xDB, 0xDA, 0x1A,
      0x1E, 0xDE, 0xDF, 0x1F, 0xDD, 0x1D, 0x1C, 0xDC, 0x14, 0xD4,
      0xD5, 0x15, 0xD7, 0x17, 0x16, 0xD6, 0xD2, 0x12, 0x13, 0xD3,
      0x11, 0xD1, 0xD0, 0x10, 0xF0, 0x30, 0x31, 0xF1, 0x33, 0xF3,
      0xF2, 0x32, 0x36, 0xF6, 0xF7, 0x37, 0xF5, 0x35, 0x34, 0xF4,
      0x3C, 0xFC, 0xFD, 0x3D, 0xFF, 0x3F, 0x3E, 0xFE, 0xFA, 0x3A,
      0x3B, 0xFB, 0x39, 0xF9, 0xF8, 0x38, 0x28, 0xE8, 0xE9, 0x29,
      0xEB, 0x2B, 0x2A, 0xEA, 0xEE, 0x2E, 0x2F, 0xEF, 0x2D, 0xED,
      0xEC, 0x2C, 0xE4, 0x24, 0x25, 0xE5, 0x27, 0xE7, 0xE6, 0x26,
      0x22, 0xE2, 0xE3, 0x23, 0xE1, 0x21, 0x20, 0xE0, 0xA0, 0x60,
      0x61, 0xA1, 0x63, 0xA3, 0xA2, 0x62, 0x66, 0xA6, 0xA7, 0x67,
      0xA5, 0x65, 0x64, 0xA4, 0x6C, 0xAC, 0xAD, 0x6D, 0xAF, 0x6F,
      0x6E, 0xAE, 0xAA, 0x6A, 0x6B, 0xAB, 0x69, 0xA9, 0xA8, 0x68,
      0x78, 0xB8, 0xB9, 0x79, 0xBB, 0x7B, 0x7A, 0xBA, 0xBE, 0x7E,
      0x7F, 0xBF, 0x7D, 0xBD, 0xBC, 0x7C, 0xB4, 0x74, 0x75, 0xB5,
      0x77, 0xB7, 0xB6, 0x76, 0x72, 0xB2, 0xB3, 0x73, 0xB1, 0x71,
      0x70, 0xB0, 0x50, 0x90, 0x91, 0x51, 0x93, 0x53, 0x52, 0x92,
      0x96, 0x56, 0x57, 0x97, 0x55, 0x95, 0x94, 0x54, 0x9C, 0x5C,
      0x5D, 0x9D, 0x5F, 0x9F, 0x9E, 0x5E, 0x5A, 0x9A, 0x9B, 0x5B,
      0x99, 0x59, 0x58, 0x98, 0x88, 0x48, 0x49, 0x89, 0x4B, 0x8B,
      0x8A, 0x4A, 0x4E, 0x8E, 0x8F, 0x4F, 0x8D, 0x4D, 0x4C, 0x8C,
      0x44, 0x84, 0x85, 0x45, 0x87, 0x47, 0x46, 0x86, 0x82, 0x42,
      0x43, 0x83, 0x41, 0x81, 0x80, 0x40
    };

    // -------------------------------------------------------------------------
    struct Settings {
      int baud;
      char parity;
      int stop;
    };

    // -------------------------------------------------------------------------
    // [baud][parity][stop]. The default values are those of the Modbus over
    // serial line specification V1.02 (3.2 and 5): 19200E1. Any other text is
    // refused: a wrong setting must not be silently replaced by another one.
    static Settings parse (const std::string & settings) {
      Settings s = { 19200, 'E', 1 };
      const size_t digits = std::min (settings.find_first_not_of ("0123456789"),
                                      settings.size());
      size_t i = digits;
      bool valid = true;

      if (digits > 0) {

        try {
          s.baud = std::stoi (settings.substr (0, digits));
          valid = s.baud > 0;
        }
        catch (const std::out_of_range &) {
          valid = false;
        }
      }

      if (i < settings.size() && std::string ("NEO").find (settings[i]) != std::string::npos) {

        s.parity = settings[i++];
        // 11 bits per character, as the Modbus specification requires
        s.stop = s.parity == 'N' ? 2 : 1;
        if (i < settings.size() && (settings[i] == '1' || settings[i] == '2')) {

          s.stop = settings[i++] - '0';
        }
      }

      if (! valid || i != settings.size()) {

        throw std::invalid_argument ("Invalid serial settings \"" + settings +
          "\", expected: baud rate, parity N, E or O, 1 or 2 stop bits, e.g. 38400E1");
      }
      return s;
    }
  }

  // ---------------------------------------------------------------------------
  //
  //                         RtuLayer Class
  //
  // ---------------------------------------------------------------------------

  // ---------------------------------------------------------------------------
  RtuLayer::RtuLayer (RtuLayer::Private &dd) : NetLayer (dd) {}

  // ---------------------------------------------------------------------------
  RtuLayer::RtuLayer (const std::string & port, const std::string & settings) :
    NetLayer (*new Private (port, settings)) {}

  // ---------------------------------------------------------------------------
  SerialMode RtuLayer::serialMode() {
    PIMP_D (RtuLayer);

    int m = modbus_rtu_get_serial_mode (d->ctx);
    if (m != -1) {
      return static_cast<SerialMode> (m);
    }
    return UnknownMode;
  }

  // ---------------------------------------------------------------------------
  bool RtuLayer::setSerialMode (SerialMode mode) {
    PIMP_D (RtuLayer);

    return (modbus_rtu_set_serial_mode (d->ctx, static_cast<int> (mode)) != -1);
  }

  // ---------------------------------------------------------------------------
  SerialRts RtuLayer::rts() {
    PIMP_D (RtuLayer);

    int r = modbus_rtu_get_rts (d->ctx);
    if (r != -1) {

      return static_cast<SerialRts> (r);
    }
    return UnknownRts;
  }

  // ---------------------------------------------------------------------------
  bool RtuLayer::setRts (SerialRts r) {
    PIMP_D (RtuLayer);

    return (modbus_rtu_set_rts (d->ctx, static_cast<int> (r)) != -1);
  }

  // ---------------------------------------------------------------------------
  int RtuLayer::rtsDelay() {
    PIMP_D (RtuLayer);

    return modbus_rtu_get_rts_delay (d->ctx);
  }

  // ---------------------------------------------------------------------------
  bool RtuLayer::setRtsDelay (int delay) {
    PIMP_D (RtuLayer);

    return (modbus_rtu_set_rts_delay (d->ctx, delay) != -1);
  }

  // ---------------------------------------------------------------------------
  bool RtuLayer::setCustomRts (CustomRts callback) {
    PIMP_D (RtuLayer);

    if (modbus_rtu_set_custom_rts (d->ctx, callback) != 0) {

      return false;
    }
    rtu::RtsCallbacks::instance().remove (d->ctx);
    d->gpioChip = -1;
    return true;
  }

  // ---------------------------------------------------------------------------
  bool RtuLayer::setCustomRts (std::function<void (bool on)> callback) {
    PIMP_D (RtuLayer);

    if (!callback) {

      errno = EINVAL;
      return false;
    }
    if (modbus_rtu_set_custom_rts (d->ctx, rtu::callRts) != 0) {

      return false;
    }
    rtu::RtsCallbacks::instance().set (d->ctx, callback);
    d->gpioChip = -1;
    return true;
  }

  // ---------------------------------------------------------------------------
  void RtuLayer::setRtsGpio (int line, int chip) {
    PIMP_D (RtuLayer);

    if (chip < 0 || line < 0) {

      throw std::invalid_argument ("The numbers of a GPIO line cannot be negative");
    }
    // Without RTS control on this system, openRtsGpio() gives the error
    setCustomRts ([d] (bool on) {
      if (d->gpio) {

        d->gpio->set (on);
      }
    });
    d->gpioChip = chip;
    d->gpioLine = line;
  }

  // ---------------------------------------------------------------------------
  std::string RtuLayer::rtsGpio() const {
    PIMP_D (const RtuLayer);

    if (d->gpio) {

      return d->gpio->description();
    }
    return d->gpioChip < 0 ? std::string() : "gpiochip" + std::to_string (d->gpioChip) +
           " line " + std::to_string (d->gpioLine);
  }

  // ---------------------------------------------------------------------------
  void RtuLayer::openRtsGpio() {
    PIMP_D (RtuLayer);

    if (d->gpioChip >= 0 && ! d->gpio) {
      const SerialRts mode = rts();

      if (mode != RtsUp && mode != RtsDown && mode != UnknownRts) {

        errno = EINVAL;
        throw std::runtime_error ("The GPIO line of RTS needs the mode RtsUp or RtsDown");
      }
      // The level between two transmissions
      d->gpio.reset (new RtsGpio (d->gpioChip, d->gpioLine, mode == RtsDown));
    }
  }

  // ---------------------------------------------------------------------------
  void RtuLayer::closeRtsGpio() {
    PIMP_D (RtuLayer);

    d->gpio.reset();
  }

  // ---------------------------------------------------------------------------
  const std::string & RtuLayer::port() const {

    return connection();
  }

  // ---------------------------------------------------------------------------
  int RtuLayer::baud() const {
    PIMP_D (const RtuLayer);

    return baud (d->settings);
  }

  // ---------------------------------------------------------------------------
  char RtuLayer::parity() const {
    PIMP_D (const RtuLayer);

    return parity (d->settings);
  }

  // ---------------------------------------------------------------------------
  int RtuLayer::stop() const {
    PIMP_D (const RtuLayer);

    return stop (d->settings);
  }

  // ---------------------------------------------------------------------------
  int RtuLayer::sendRawMessage (const Message * msg) {
    PIMP_D (const RtuLayer);

    // libmodbus adds the CRC itself, waits for the silence before the frame and
    // drives the RTS line
    if (msg->aduSize() < 4) {
      errno = EINVAL;
      return -1;
    }
    return modbus_send_raw_request (d->ctx, msg->adu(),
                                    static_cast<int> (msg->aduSize()) - 2);
  }

  // ---------------------------------------------------------------------------
  bool RtuLayer::prepareToSend (Message & msg) {

    if (msg.net() == Rtu && msg.size() >= 1 && msg.aduSize() + 2 <= msg.maxAduLength()) {
      size_t aduSize = msg.aduSize();
      uint8_t * adu = msg.adu();

      uint16_t crc = crc16 (adu, aduSize);
      adu[aduSize++] = crc >> 8;
      adu[aduSize++] = crc & 0xFF;
      msg.setAduSize (aduSize);
      return true;
    }
    return false;
  }

  // ---------------------------------------------------------------------------
  bool RtuLayer::checkMessage (const Message & msg) {

    return msg.net() == Rtu && msg.aduSize() >= 4 &&
           crc16 (msg.adu(), msg.aduSize() - 2) == msg.crc ();
  }

  // ---------------------------------------------------------------------------
  // static
  int RtuLayer::baud (const std::string & settings) {

    return rtu::parse (settings).baud;
  }

  // ---------------------------------------------------------------------------
  // static
  char RtuLayer::parity (const std::string & settings) {

    return rtu::parse (settings).parity;
  }

  // ---------------------------------------------------------------------------
  // static
  int RtuLayer::stop (const std::string & settings) {

    return rtu::parse (settings).stop;
  }

  // ---------------------------------------------------------------------------
  // static
  uint16_t RtuLayer::crc16 (const uint8_t * buf, uint16_t count) {
    uint8_t crcHi = 0xFF; /* high CRC byte initialized */
    uint8_t crcLo = 0xFF; /* low CRC byte initialized */
    unsigned int i; /* will index into CRC lookup */

    /* pass through message buffer */
    while (count--) {

      i = crcHi ^ *buf++; /* calculate the CRC  */
      crcHi = crcLo ^ rtu::CrcHiTable[i];
      crcLo = rtu::CrcLoTable[i];
    }

    return (crcHi << 8 | crcLo);
  }

  // ---------------------------------------------------------------------------
  //
  //                         RtuLayer::Private Class
  //
  // ---------------------------------------------------------------------------

  // ---------------------------------------------------------------------------
  // The name that the system needs to open the port. Windows only opens the ports
  // above COM9 with the prefix \\.\ in front of their name.
  static std::string systemName (const std::string & port) {
#ifdef _WIN32
    if (port.size() > 4 && (port[0] == 'C' || port[0] == 'c') &&
        (port[1] == 'O' || port[1] == 'o') && (port[2] == 'M' || port[2] == 'm') &&
        port.find_first_not_of ("0123456789", 3) == std::string::npos) {

      return "\\\\.\\" + port;
    }
#endif
    return port;
  }

  // ---------------------------------------------------------------------------
  RtuLayer::Private::~Private() {

    rtu::RtsCallbacks::instance().remove (ctx);
  }

  // ---------------------------------------------------------------------------
  RtuLayer::Private::Private (const std::string & port, const std::string & settings) :
    NetLayer::Private (Rtu, port, settings, MODBUS_RTU_MAX_ADU_LENGTH),
    gpioChip (-1), gpioLine (0) {

    // RTU MUST BE 8-bits
    ctx = modbus_new_rtu (systemName (port).c_str(), RtuLayer::baud (settings),
                          RtuLayer::parity (settings), 8,
                          RtuLayer::stop (settings));
    if (! ctx) {
      throw std::invalid_argument (
        "Unable to create RTU Modbus Backend("
        + port + "," + settings + ")\n" + lastError());
    }
  }
}

/* ========================================================================== */
