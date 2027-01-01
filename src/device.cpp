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
#include <modbuspp/rtulayer.h>
#include <modbuspp/tcplayer.h>
#include <modbuspp/message.h>
#include "device_p.h"
#include "trace_p.h"
#include "config.h"
#include <chrono>
#include <thread>
#include <sstream>
#include <iomanip>

using json = nlohmann::json;

namespace Modbus {

  // ---------------------------------------------------------------------------
  //
  //                             Device Class
  //
  // ---------------------------------------------------------------------------

  // ---------------------------------------------------------------------------
  Device::Device (Device::Private &dd) : d_ptr (&dd) {}

  // ---------------------------------------------------------------------------
  Device::Device () :  d_ptr (new Private (this)) {}

  // ---------------------------------------------------------------------------
  Device::Device (Net net, const std::string & connection,
                  const std::string & settings) : Device () {
    PIMP_D (Device);

    d->setBackend (net, connection, settings);
  }

  // ---------------------------------------------------------------------------
  Device::Device (const std::string & jsonfile,
                  const std::string & key) : Device () {
    PIMP_D (Device);

    d->setConfigFromFile (jsonfile, key);
  }

  // ---------------------------------------------------------------------------
  Device::~Device() {

    // std::cout << "-- ~Device --" << std::endl;
    close();
  }

  // ---------------------------------------------------------------------------
  std::string Device::connection() const {

    return isValid() ? backend().connection() : std::string ("No backend !");
  }

  // ---------------------------------------------------------------------------
  std::string Device::settings() const {

    return isValid() ? backend().settings() : std::string ("Unknown !");
  }

  // ---------------------------------------------------------------------------
  bool Device::open() {

    if (isValid()) {

      if (!isOpen()) {
        PIMP_D (Device);

        d->openError.clear();
        d->isOpen = d->open();
        if (!d->isOpen && d->openError.empty()) {
          const int savedErrno = errno;

          d->openError = d->linkName (*d->backend) + ": " + modbus_strerror (savedErrno);
          errno = savedErrno;
        }
      }
    }
    return isOpen();
  }

  // ---------------------------------------------------------------------------
  std::string Device::openError() const {
    PIMP_D (const Device);

    return isValid() ? d->openError : std::string ("No backend !");
  }

  // ---------------------------------------------------------------------------
  void Device::close() {

    if (isOpen()) {
      PIMP_D (Device);

      d->close();
      d->isOpen = false;
    }
  }

  // ---------------------------------------------------------------------------
  int Device::flush() {

    if (isValid()) {
      PIMP_D (Device);

      return modbus_flush (d->ctx());
    }
    throw std::runtime_error ("Backend not set !");
  }

  // ---------------------------------------------------------------------------
  bool
  Device::isOpen() const {
    PIMP_D (const Device);

    return d->isOpen;
  }

  // ---------------------------------------------------------------------------
  bool
  Device::isConnected() const {

    if (isValid()) {
      PIMP_D (const Device);

      return d->isOpen && d->isConnected();
    }
    return false;
  }

  // ---------------------------------------------------------------------------
  bool Device::isValid() const {
    PIMP_D (const Device);

    return d->backend != 0;
  }

  // ---------------------------------------------------------------------------
  bool Device::setBackend (Net net, const std::string & connection,
                           const std::string & settings) {
    if (!isValid()) {
      PIMP_D (Device);

      d->setBackend (net, connection, settings);
      return true;
    }
    return false;
  }

  // ---------------------------------------------------------------------------
  bool Device::setConfig (const std::string & jsonfile,
                          const std::string & key) {
    if (!isValid()) {
      PIMP_D (Device);

      d->setConfigFromFile (jsonfile, key);
      return true;
    }
    return false;
  }

  // ---------------------------------------------------------------------------
  bool Device::setRecoveryLink (bool recovery) {
    PIMP_D (Device);

    d->recoveryLink = recovery;
    return true;
  }

  // ---------------------------------------------------------------------------
  bool Device::recoveryLink() const {
    PIMP_D (const Device);

    return d->recoveryLink;
  }

  // ---------------------------------------------------------------------------
  NetLayer & Device::backend() const {

    if (isValid()) {
      PIMP_D (const Device);

      return *d->backend;
    }
    throw std::domain_error ("Unable to return backend !");
  }

  // ---------------------------------------------------------------------------
  RtuLayer & Device::rtu() {

    if (net() == Rtu) {
      PIMP_D (Device);

      return * reinterpret_cast<RtuLayer *> (d->backend);
    }
    throw std::domain_error ("Unable to return RTU layer !");
  }

  // ---------------------------------------------------------------------------
  TcpLayer & Device::tcp() {

    if (net() == Tcp) {
      PIMP_D (Device);

      return * reinterpret_cast<TcpLayer *> (d->backend);
    }
    throw std::domain_error ("Unable to return TCP layer !");
  }

  // ---------------------------------------------------------------------------
  bool Device::setResponseTimeout (const Timeout & t) {

    if (isValid()) {
      PIMP_D (Device);

      return modbus_set_response_timeout (d->ctx(), t.sec(), t.usec()) == 0;
    }
    throw std::runtime_error ("Backend not set !");
  }

  // ---------------------------------------------------------------------------
  bool Device::setResponseTimeout (const double & t) {

    return setResponseTimeout (Timeout (t));
  }

  // ---------------------------------------------------------------------------
  bool Device::responseTimeout (Timeout & t) {

    if (isValid()) {
      PIMP_D (Device);

      return modbus_get_response_timeout (d->ctx(), &t.m_sec, &t.m_usec) == 0;
    }
    throw std::runtime_error ("Backend not set !");
  }

  // ---------------------------------------------------------------------------
  double Device::responseTimeout () {
    Timeout t;

    responseTimeout (t);
    return t.value();
  }

  // ---------------------------------------------------------------------------
  bool Device::setByteTimeout (const Timeout & t) {

    if (isValid()) {
      PIMP_D (Device);

      return modbus_set_byte_timeout (d->ctx(), t.sec(), t.usec()) == 0;
    }
    throw std::runtime_error ("Backend not set !");
  }

  // ---------------------------------------------------------------------------
  bool Device::setByteTimeout (const double & t) {

    return setByteTimeout (Timeout (t));
  }

  // ---------------------------------------------------------------------------
  bool Device::byteTimeout (Timeout & t) {

    if (isValid()) {
      PIMP_D (Device);

      return modbus_get_byte_timeout (d->ctx(), &t.m_sec, &t.m_usec) == 0;
    }
    throw std::runtime_error ("Backend not set !");
  }

  // ---------------------------------------------------------------------------
  double Device::byteTimeout () {
    Timeout t;

    byteTimeout (t);
    return t.value();
  }

  // ---------------------------------------------------------------------------
  bool Device::setIndicationTimeout (const Timeout & t) {

    if (isValid()) {
      PIMP_D (Device);

      return modbus_set_indication_timeout (d->ctx(), t.sec(), t.usec()) == 0;
    }
    throw std::runtime_error ("Backend not set !");
  }

  // ---------------------------------------------------------------------------
  bool Device::setIndicationTimeout (const double & t) {

    return setIndicationTimeout (Timeout (t));
  }

  // ---------------------------------------------------------------------------
  bool Device::indicationTimeout (Timeout & t) {

    if (isValid()) {
      PIMP_D (Device);

      return modbus_get_indication_timeout (d->ctx(), &t.m_sec, &t.m_usec) == 0;
    }
    throw std::runtime_error ("Backend not set !");
  }

  // ---------------------------------------------------------------------------
  double Device::indicationTimeout () {
    Timeout t;

    indicationTimeout (t);
    return t.value();
  }

  // ---------------------------------------------------------------------------
  bool Device::setDebug (bool debug) {

    if (isValid()) {
      PIMP_D (Device);

      if (modbus_set_debug (d->ctx(), debug ? TRUE : FALSE) == 0) {

        d->debug = debug;
      }
      return d->debug == debug;
    }
    throw std::runtime_error ("Backend not set !");
  }

  // ---------------------------------------------------------------------------
  bool Device::enableQuirks (unsigned int mask) {

    if (isValid()) {
      PIMP_D (Device);

      return modbus_enable_quirks (d->ctx(), mask) == 0;
    }
    throw std::runtime_error ("Backend not set !");
  }

  // ---------------------------------------------------------------------------
  bool Device::disableQuirks (unsigned int mask) {

    if (isValid()) {
      PIMP_D (Device);

      return modbus_disable_quirks (d->ctx(), mask) == 0;
    }
    throw std::runtime_error ("Backend not set !");
  }

  // ---------------------------------------------------------------------------
  bool Device::debug () const {
    PIMP_D (const Device);

    return d->debug;
  }

  // ---------------------------------------------------------------------------
  Net Device::net() const {

    if (isValid()) {

      return backend().net();
    }
    return NoNet;
  }

  /* ---------------------------------------------------------------------------
   * Inspired by msg_send from modbus.c :
   * Copyright © 2001-2011 Stéphane Raimbault <stephane.raimbault@gmail.com>
   *
   * SPDX-License-Identifier: LGPL-2.1-or-later
   */
  int Device::sendRawMessage (Message * msg, bool prepareBefore) {

    if (isValid()) {
      PIMP_D (Device);
      int rc;

      if (prepareBefore) {

        if (!backend().prepareToSend (*msg)) {

          errno = EINVAL;
          return -1;
        }
      }

      if (d->debug) {

        std::ostringstream oss;

        msg->print (oss, '[', ']');
        trace (TraceDebug, oss.str());
      }

      do {
        rc = backend().sendRawMessage (msg);

        if (rc == -1) {

          d->printError();
          if (d->recoveryLink && !msg->isResponse()) {
            int saved_errno = errno;
            long timeout = responseTimeout() * 1000;

            if ( (errno == EBADF || errno == ECONNRESET || errno == EPIPE)) {

              d->close ();
              std::this_thread::sleep_for (std::chrono::milliseconds (timeout));
              d->open ();
            }
            else {

              std::this_thread::sleep_for (std::chrono::milliseconds (timeout));
              flush();
            }
            errno = saved_errno;
          }
        }
      }
      while (d->recoveryLink && rc == -1 && !msg->isResponse());

      if (rc > 0 && rc != static_cast<int> (msg->aduSize())) {

        errno = EMBBADDATA;
        return -1;
      }

      return rc;
    }
    throw std::runtime_error ("Backend not set !");
  }

  // ---------------------------------------------------------------------------
  int Device::sendRawMessage (Message & msg, bool prepareBefore) {

    return sendRawMessage (&msg, prepareBefore);
  }

  // ---------------------------------------------------------------------------
  // static
  std::string Device::lastError() {

    return NetLayer::lastError();
  }

  // ---------------------------------------------------------------------------
  //
  //                         Device::Private Class
  //
  // ---------------------------------------------------------------------------

  // ---------------------------------------------------------------------------
  Device::Private::Private (Device * q) :
    q_ptr (q), isOpen (false), backend (0), recoveryLink (false),
    debug (false) {}

  // ---------------------------------------------------------------------------
  Device::Private::~Private() {

    delete backend;
  }

  // ---------------------------------------------------------------------------
  void Device::Private::setConfigFromFile (const std::string & jsonfile,
      const std::string & key) {

    // read a JSON file
    std::ifstream ifs (jsonfile);

    if (ifs.is_open()) {
      json j;

      try {

        ifs >> j;
        if (! key.empty() && j.contains (key)) {

          setConfig (j.at (key));
        }
        else if (key.empty() || j.contains ("mode")) {

          setConfig (j); // this file only describes one object
        }
        else {

          throw std::invalid_argument ("\"" + key + "\" is missing");
        }
      }
      catch (const json::exception & e) {

        throw std::invalid_argument (jsonfile + ": " + e.what());
      }
      catch (const std::invalid_argument & e) {

        throw std::invalid_argument (jsonfile + ": " + e.what());
      }
      if (debug) {
        std::ostringstream oss;

        oss << "----=== [" << jsonfile << "] ===----" << std::endl;
        oss << std::setw (2) << j << std::endl;
        trace (TraceDebug, oss.str());
      }

    }
    else {

      throw std::system_error (errno, std::system_category(),
                               "failed to open " + jsonfile);
    }
  }

  // ---------------------------------------------------------------------------
  // virtual
  void Device::Private::setConfig (const nlohmann::json & config) {
    PIMP_Q (Device);

    Json::setConfig (q, config);
  }

  // ---------------------------------------------------------------------------
  // virtual
  void Device::Private::setBackend (Net net, const std::string & connection,
                                    const std::string & settings) {

    switch (net) {

      case Tcp:
        backend = new TcpLayer (connection, settings);
        break;

      case Rtu:
        backend = new RtuLayer (connection, settings);
        break;

      default:
        throw std::invalid_argument (
          "Unable to create Modbus Device for this net !");
        break;
    }
  }

  // ---------------------------------------------------------------------------
  bool
  Device::Private::open () {

    if (debug && backend->net() == Rtu) {
      const RtuLayer & rtu = *static_cast<RtuLayer *> (backend);

      if (rtu.stop() != (rtu.parity() == 'N' ? 2 : 1)) {

        std::ostringstream oss;

        oss << "WARNING " << rtu.port() << ": 8" << rtu.parity() << rtu.stop()
            << " does not follow the Modbus specification, which requires 8"
            << rtu.parity() << (rtu.parity() == 'N' ? 2 : 1);
        trace (TraceWarning, oss.str());
      }
    }

    if (modbus_connect (ctx()) == 0) {
      // avoid that the slave takes the pulse of 40μs created by the
      // driver when opening the port as a start bit.

      std::this_thread::sleep_for (std::chrono::milliseconds (20));
      return true;
    }
    return false;
  }

  // ---------------------------------------------------------------------------
  void
  Device::Private::close() {

    modbus_close (ctx());
  }

  // ---------------------------------------------------------------------------
  int Device::Private::defaultSlave (int addr) const {

    if (addr < 0 && backend != 0) {

      return backend->net() == Rtu ? Broadcast : TcpSlave;
    }
    return addr;
  }

  // ---------------------------------------------------------------------------
  bool
  Device::Private::isConnected() const {

    return (modbus_get_socket (ctx()) >= 0);
  }

  // ---------------------------------------------------------------------------
  // static
  std::string Device::Private::linkName (const NetLayer & link) {

    if (link.net() == Tcp) {
      const std::string & host = link.connection();
      const std::string node = host.empty() ? std::string ("*") : host;

      return (node.find (':') == std::string::npos ? node : "[" + node + "]")
             + ":" + link.settings();
    }
    return link.connection();
  }

  // ---------------------------------------------------------------------------
  void Device::Private::printError (const char * what) const {

    if (debug) {

      std::string text = std::string ("ERROR ") + modbus_strerror (errno);
      if (what) {

        text += std::string (": ") + what;
      }
      trace (TraceError, text);
    }
  }

  // ---------------------------------------------------------------------------
  //
  //                        Modbus::Json Namespace
  //
  // ---------------------------------------------------------------------------
  namespace Json {

    // -------------------------------------------------------------------------
    static bool getTimeout (const nlohmann::json & j, const char * key, double & ms) {

      if (get (j, key, ms)) {

        if (ms < 0) {

          throw std::invalid_argument ("\"" + std::string (key) + "\" cannot be negative");
        }
        return true;
      }
      return false;
    }

    // -------------------------------------------------------------------------
    void setConfig (Device * dev, const nlohmann::json & config) {
      const auto connection = get<std::string> (config, "connection");
      const auto settings = get<std::string> (config, "settings");
      const auto net = get<Net> (config, "mode");

      if (dev->setBackend (net, connection, settings)) {
        bool b;
        double ms;

        if (get (config, "recovery-link", b)) {

          dev->setRecoveryLink (b);
        }
        if (get (config, "debug", b)) {

          dev->setDebug (b);
        }
        if (getTimeout (config, "response-timeout", ms)) {

          dev->setResponseTimeout (ms / 1000);
        }
        if (getTimeout (config, "byte-timeout", ms)) {

          dev->setByteTimeout (ms / 1000);
        }

        const auto rtu = config.find ("rtu");
        if (rtu != config.end() && net == Rtu) {
          SerialMode mode;
          SerialRts rts;
          int delay;

          if (get (*rtu, "mode", mode)) {

            // No effect on the port, which is not open yet: only open() creates it
            dev->rtu().setSerialMode (mode);
          }
          if (get (*rtu, "rts", rts)) {

            dev->rtu().setRts (rts);
          }
          if (get (*rtu, "rts-delay", delay)) {

            dev->rtu().setRtsDelay (delay); // microseconds
          }
        }
      }
    }
  }
}

/* ========================================================================== */
