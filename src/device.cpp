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
#include <algorithm>
#include <chrono>
#include <fstream>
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
  bool Device::setConfigFromText (const std::string & text, const std::string & key) {

    if (!isValid()) {
      PIMP_D (Device);
      std::istringstream iss (text);

      d->setConfigFromStream (iss, std::string(), key);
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

    std::ifstream ifs (jsonfile);

    if (! ifs.is_open()) {

      throw std::system_error (errno, std::system_category(),
                               "failed to open " + jsonfile);
    }
    setConfigFromStream (ifs, jsonfile, key);
  }

  // ---------------------------------------------------------------------------
  // The object of this name or, without any name, the only one of the file
  static const json & findObject (const json & j, const std::string & key) {

    if (! key.empty() && j.contains (key)) {

      return j.at (key);
    }
    if (j.contains ("mode")) {

      return j; // this file only describes one object
    }

    const json * found = nullptr;
    size_t count = 0;
    std::string names;
    for (auto it = j.begin(); j.is_object() && it != j.end(); ++it) {

      if (it->is_object() && it->contains ("mode")) {

        found = & *it;
        count++;
        names += (names.empty() ? "" : ", ") + it.key();
      }
    }
    if (! key.empty()) {

      throw std::invalid_argument ("\"" + key + "\" is missing" +
                                   (names.empty() ? "" : ", this file describes: " + names));
    }
    if (count > 1) {

      throw std::invalid_argument ("the name of an object is needed, among: " + names);
    }
    return found ? *found : j;
  }

  // ---------------------------------------------------------------------------
  // name is that of the file, or is empty
  void Device::Private::setConfigFromStream (std::istream & is, const std::string & name,
      const std::string & key) {
    const std::string prefix = name.empty() ? name : name + ": ";
    json j;

    try {

      is >> j;
      const json & config = findObject (j, key);
      setConfig (config);

      std::vector<std::string> warnings;
      checkConfig (config, warnings);
      for (const auto & w : warnings) {

        trace (TraceWarning, "WARNING " + prefix + w);
      }
    }
    catch (const json::exception & e) {

      throw std::invalid_argument (prefix + e.what());
    }
    catch (const std::invalid_argument & e) {

      throw std::invalid_argument (prefix + e.what());
    }
    if (debug) {
      std::ostringstream oss;

      oss << "----=== [" << (name.empty() ? "JSON" : name) << "] ===----" << std::endl;
      oss << std::setw (2) << j << std::endl;
      trace (TraceDebug, oss.str());
    }
  }

  // ---------------------------------------------------------------------------
  // virtual
  void Device::Private::checkConfig (const nlohmann::json & config,
                                     std::vector<std::string> & warnings) const {

    Json::checkDevice (config, { "slaves" }, "", warnings);
    Json::checkSlaves (config, "", warnings);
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
  // The port may work all the same: most USB adapters do not need this mode
  static void traceNoRs485 (const RtuLayer & rtu, int error) {

    trace (TraceWarning, "WARNING " + rtu.port() + ": the RS485 mode is not available on this port (" +
           modbus_strerror (error) + ")");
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

    if (backend->net() == Rtu) {

      // First: the driver must already listen when the port is opened
      try {

        static_cast<RtuLayer *> (backend)->openRtsGpio();
      }
      catch (const std::runtime_error & e) {
        const int savedErrno = errno;

        openError = linkName (*backend) + ": " + e.what();
        errno = savedErrno;
        return false;
      }
    }

    if (modbus_connect (ctx()) == 0) {
      // avoid that the slave takes the pulse of 40μs created by the
      // driver when opening the port as a start bit.

      std::this_thread::sleep_for (std::chrono::milliseconds (20));
      if (backend->net() == Rtu) {
        RtuLayer & rtu = *static_cast<RtuLayer *> (backend);

        // libmodbus has just asked for this mode: asks again, to know the answer
        if (rtu.serialMode() == Rs485 && ! rtu.setSerialMode (Rs485)) {

          traceNoRs485 (rtu, errno);
        }
      }
      return true;
    }
    const int savedErrno = errno;
    closeRtsGpio();
    errno = savedErrno;
    return false;
  }

  // ---------------------------------------------------------------------------
  void Device::Private::closeRtsGpio() {

    if (backend->net() == Rtu) {

      static_cast<RtuLayer *> (backend)->closeRtsGpio();
    }
  }

  // ---------------------------------------------------------------------------
  void
  Device::Private::close() {

    modbus_close (ctx());
    closeRtsGpio();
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
    // "7" or 7: line 7 of gpiochip0, "1:7": line 7 of gpiochip1
    static void setRtsGpio (RtuLayer & rtu, const nlohmann::json & j) {
      const std::string text = j.is_string() ? j.get<std::string>() : j.dump();
      const size_t colon = text.find (':');
      const std::string chip = colon == std::string::npos ? "0" : text.substr (0, colon);
      const std::string line = colon == std::string::npos ? text : text.substr (colon + 1);

      for (const std::string & number : { chip, line }) {

        if (number.empty() || number.size() > 5 ||
            number.find_first_not_of ("0123456789") != std::string::npos) {

          throw std::invalid_argument ("invalid value " + j.dump() + " for \"rts-gpio\", expected: "
                                       "the number of a line, \"7\", or of a chip and a line, \"1:7\"");
        }
      }
      rtu.setRtsGpio (std::stoi (line), std::stoi (chip));
    }

    // -------------------------------------------------------------------------
    // Adds to warnings the keys of j that are not known
    static void checkKeys (const nlohmann::json & j, const std::vector<std::string> & known,
                           const std::string & place, std::vector<std::string> & warnings) {

      for (auto it = j.begin(); j.is_object() && it != j.end(); ++it) {
        const std::string & key = it.key();

        // These ones belong to the user
        if (key.compare (0, 1, "_") != 0 && key != "name" &&
            std::find (known.begin(), known.end(), key) == known.end()) {

          warnings.push_back (place + "unknown key \"" + key + "\", ignored");
        }
      }
    }

    // -------------------------------------------------------------------------
    static std::string element (const std::string & place, const char * key, size_t i) {

      return place + key + "[" + std::to_string (i) + "]: ";
    }

    // -------------------------------------------------------------------------
    void checkDevice (const nlohmann::json & j, std::vector<std::string> known,
                      const std::string & place, std::vector<std::string> & warnings) {

      for (const char * key : { "mode", "connection", "settings", "debug", "response-timeout",
                                "byte-timeout", "indication-timeout", "recovery-link",
                                "max-slave-quirk", "broadcast-reply-quirk", "rtu" }) {

        known.push_back (key);
      }
      checkKeys (j, known, place, warnings);

      const auto rtu = j.find ("rtu");
      if (rtu != j.end()) {

        checkKeys (*rtu, { "mode", "rts", "rts-gpio", "rts-delay" }, place + "rtu: ", warnings);
      }
    }

    // -------------------------------------------------------------------------
    void checkSlaves (const nlohmann::json & j, const std::string & place,
                      std::vector<std::string> & warnings) {
      const auto slaves = j.find ("slaves");

      for (size_t i = 0; slaves != j.end() && i < slaves->size(); i++) {
        const nlohmann::json & s = (*slaves) [i];
        const std::string slave = element (place, "slaves", i);

        checkKeys (s, { "id", "pdu-adressing", "blocks" }, slave, warnings);
        const auto blocks = s.find ("blocks");
        for (size_t k = 0; blocks != s.end() && k < blocks->size(); k++) {

          checkKeys ( (*blocks) [k], { "table", "quantity", "starting-address", "data-type",
                                       "endian", "values", "values-address" },
                      element (slave, "blocks", k), warnings);
        }
      }
    }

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
        // Before the slaves, whose address may need it
        if (get (config, "max-slave-quirk", b) && b) {

          dev->enableQuirks (QuirkMaxSlave);
        }
        if (get (config, "broadcast-reply-quirk", b) && b) {

          dev->enableQuirks (QuirkReplyToBroadcast);
        }
        if (getTimeout (config, "indication-timeout", ms)) {

          dev->setIndicationTimeout (ms / 1000);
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

            // Applied by open(), except on the systems without this mode
            if (! dev->rtu().setSerialMode (mode) && mode == Rs485) {

              traceNoRs485 (dev->rtu(), errno);
            }
          }
          const bool hasRts = get (*rtu, "rts", rts);
          const auto gpio = rtu->find ("rts-gpio");
          if (gpio != rtu->end()) {

            if (! hasRts || rts == RtsNone) {

              throw std::invalid_argument ("\"rts-gpio\" needs \"rts\": \"down\" or \"up\"");
            }
            setRtsGpio (dev->rtu(), *gpio);
          }
          if (hasRts) {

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
