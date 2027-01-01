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
#include <modbuspp/netlayer.h>

namespace Modbus {

  /**
   * @class RtuLayer
   * @brief RTU serial link layer
   *
   * This class can not and should not be instantiated by the user.
   * It provides access to properties and methods specific to the RTU layer.
   *
   * An instance of this class is created by the constructor @b Device::Device()
   * of the @b Device class (or its derived classes) if the RTU layer is selected.
   *
   * Access to this instance is done using the Device::rtu() method.
   *
   * @sa Device::Device()
   * @sa Device::rtu()
   * 
   * @author Pascal JEAN, aka epsilonrt
   * @copyright GNU Lesser General Public License
   */
  class RtuLayer : public NetLayer {
    public:

      /**
       * @brief Constructor
       */
      RtuLayer (const std::string & port, const std::string & settings);

      /**
       * @brief Name of the serial port
       *
       * This property specifies the name of the serial port handled by the
       *  OS, eg. "/dev/ttyS0" or "/dev/ttyUSB0".
       */
      const std::string & port() const;

      /**
       * @brief Return the baudrate
       */
      int baud() const;

      /**
       * @brief Return the parity
       */
      char parity() const;

      /**
       * @brief Return the bits of stop
       */
      int stop() const;

      /**
       * @brief Get the current serial mode
       *
       * This function shall return the serial mode currently used.
       *
       * - @b Rs232: the serial line is set for RS232 communication. RS-232
       *  (Recommended Standard 232) is the traditional name for a series of
       *  standards  for serial binary single-ended data and control signals
       *  connecting between a DTE (Data Terminal Equipment) and a DCE
       *  (Data Circuit-terminating  Equipment).
       *  It is commonly used in computer serial ports
       * - @b Rs485: the serial line is set for RS485 communication. EIA-485,
       *  also known as TIA/EIA-485 or RS-485, is a standard defining the electrical
       *  characteristics of drivers and receivers for use in balanced digital
       *  multipoint systems. This standard is widely used for communications in
       *  industrial  automation because it can be used effectively over long
       *  distances and in  electrically noisy environments.
       * .
       * This function is only available on Linux kernels 2.6.28 onwards.
       *
       * @return return the current mode if successful.
       * Otherwise it shall return @b UnknownMode (-1) and set errno.
       * @sa setSerialMode()
       */
      SerialMode serialMode();

      /**
       * @brief Set the serial mode
       *
       * This function shall set the selected serial mode @b mode. If the port is not
       * open yet, the mode is set by Device::open(), which writes a @b TraceWarning
       * message if the driver of the port does not have it, see setTraceHandler().
       *
       * @return true if successful.
       * Otherwise it shall return false and set errno.
       * @sa serialMode()
       */
      bool setSerialMode (SerialMode mode);

      /**
       * @brief Get the current RTS mode
       *
       * This function shall get the current Request To Send mode
       *
       * @return the current RTS mode if successful.
       * Otherwise it shall return @b UnknownRts (-1) and set errno.
       * @sa setRts()
       */
      SerialRts rts();

      /**
       * @brief Set the RTS mode
       *
       * This function shall set the Request To Send mode to communicate on a
       * RS485 serial bus.
       *
       * @return true if successful.
       * Otherwise it shall return false and set errno.
       * @sa rts()
       */
      bool setRts (SerialRts rts);

      /**
       * @brief Get the current RTS delay
       *
       * This function shall get the current Request To Send delay period.
       * @return the current RTS delay in microseconds if successful.
       * Otherwise it shall return -1 and set errno.
       * @sa setRtsDelay()
       */
      int rtsDelay();

      /**
       * @brief Set the RTS delay
       *
       * This function shall set the Request To Send delay period in microseconds.
       *
       * @return true if successful.
       * Otherwise it shall return false and set errno.
       * @sa rtsDelay()
       */
      bool setRtsDelay (int us);

      /**
       * @brief Function that changes the direction of the RS485 driver
       *
       * @param ctx context of the layer, the one returned by @b context()
       * @param on true before sending, false after, or the opposite with
       * @b RtsDown
       */
      typedef void (*CustomRts) (modbus_t * ctx, int on);

      /**
       * @brief Replace the control of the RTS signal by a custom function
       *
       * For example to drive the direction of a RS485 transceiver with a GPIO.
       * It is used once the RTS mode is enabled with setRts(), which calls it
       * a first time.
       *
       * @return true if successful.
       * Otherwise it shall return false and set errno, to @b ENOTSUP if the
       * system has no RTS control (Windows).
       * @sa setRts()
       */
      bool setCustomRts (CustomRts callback);

      /**
       * @brief Replace the control of the RTS signal by a function object
       *
       * As above, with a function that may keep its own data, e.g. the GPIO to use:
       * @code
       * mb.rtu().setCustomRts ([&gpio] (bool on) { gpio.write (on); });
       * mb.rtu().setRts (RtsUp);
       * @endcode
       * It is called by the threads that use the device. Its exceptions are ignored.
       *
       * @param callback function that receives true before sending, false after, or the
       * opposite with @b RtsDown
       * @return true if successful.
       * Otherwise it shall return false and set errno, to @b ENOTSUP if the
       * system has no RTS control (Windows).
       */
      bool setCustomRts (std::function<void (bool on)> callback);

      /**
       * @brief Use a GPIO line instead of the RTS signal of the port
       *
       * For the RS485 drivers whose direction is given by a pin of the board. It needs
       * Linux 5.10 or later, but no root privileges: the user must be in the group of
       * @b /dev/gpiochipN. Nothing depends on the board: the numbers are those of the
       * kernel, given by the command @b gpioinfo.
       *
       * The levels are those of a RTS signal, which is active low. With
       * setRts (RtsDown), the line is high when sending, as most of the drivers need,
       * and low the rest of the time. With setRts (RtsUp), it is the opposite.
       *
       * The line is taken by Device::open() and released by Device::close(). If it
       * cannot be used, open() fails and Device::openError() tells why.
       * It replaces the function of setCustomRts().
       *
       * @param line number of the line in the chip
       * @param chip N of @b /dev/gpiochipN
       * @throw std::invalid_argument if a number is negative
       */
      void setRtsGpio (int line, int chip = 0);

      /**
       * @brief GPIO line used for RTS, for the messages of a program
       *
       * @return the numbers of the line, with the names given by the system if the port
       * is open. An empty string without setRtsGpio().
       */
      std::string rtsGpio() const;

      /**
       * @overload
       *
       * @note On Windows, the CRC of the message is always recalculated.
       */
      virtual int sendRawMessage (const Message * msg);
      
      /**
       * @overload
       */
      virtual bool prepareToSend (Message & msg);

      /**
       * @overload
       */
      static bool checkMessage (const Message & msg);

      /**
       * @brief Extracts the baudrate from a settings string.
       *
       * The settings are the baudrate, the parity (N, E or O) and the number of
       * stop bits (1 or 2), without any separator, e.g. 38400E1.
       *
       * The Modbus specification requires 11 bits per character in RTU, so 1 stop
       * bit with a parity (E1, O1) and 2 stop bits without (N2). These are the
       * default numbers of stop bits. The other ones (N1, E2, O2) do not follow
       * the specification, but they are used if they are written, as some
       * devices need them.
       *
       * @return the baudrate found. If there is none, returns the default
       * value, ie 19200.
       * @throw std::invalid_argument if the settings are not valid, e.g. "abc" or
       * "9600N3". If the serial port cannot use the baudrate, Device::open()
       * fails, with errno equal to EINVAL.
       */
      static int baud (const std::string & settings);

      /**
       * @brief Extracts the parity from a settings string.
       * @return the parity found. If there is none, returns the default
       * value, ie E, as the Modbus specification requires.
       * @throw std::invalid_argument if the settings are not valid.
       * @sa baud(const std::string &)
       */
      static char parity (const std::string & settings);

      /**
       * @brief Extracts the number of stop bits from a settings string.
       * @return the number found. If there is none, returns the number required
       * by the Modbus specification: 2 without parity, otherwise 1.
       * @throw std::invalid_argument if the settings are not valid.
       * @sa baud(const std::string &)
       */
      static int stop (const std::string & settings);

      /**
       * @brief Performing Modbus CRC16 generation of the buffer @b buf
       */
      static uint16_t crc16 (const uint8_t * buf, uint16_t count);

    protected:
      class Private;
      RtuLayer (Private &dd);

    private:
      friend class Device;
      // Throw a std::runtime_error, with errno
      void openRtsGpio();
      void closeRtsGpio();

      PIMP_DECLARE_PRIVATE (RtuLayer)
  };
}

/* ========================================================================== */
