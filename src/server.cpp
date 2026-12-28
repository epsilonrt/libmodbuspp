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
#include <algorithm>
#include <fstream>
#include <iostream> // for debug
#include <sstream>
#include <vector>
#ifdef _WIN32
# include <winsock2.h>
#else
# include <sys/select.h>
# include <sys/socket.h>
# include <fcntl.h>
# include <unistd.h>
#endif
#include "server_p.h"
#include "linesilence_p.h"
#include "config.h"

using json = nlohmann::json;

namespace Modbus {

  namespace {

    // -------------------------------------------------------------------------
    // Functions that BufferedSlave can forward to its device
    bool isRoutable (Function f) {

      switch (f) {
        case ReadCoils:
        case ReadDiscreteInputs:
        case ReadHoldingRegisters:
        case ReadInputRegisters:
        case ReportServerId:
        case WriteSingleCoil:
        case WriteSingleRegister:
        case WriteMultipleCoils:
        case WriteMultipleRegisters:
          return true;
        default:
          break;
      }
      return false;
    }

    // -------------------------------------------------------------------------
    // Exception code to return to the client when the device has failed
    int exceptionCode (int error) {

      if (error >= EMBXILFUN && error <= EMBXGTAR) {

        return error - MODBUS_ENOBASE; // exception returned by the device itself
      }
      if (error == EMBMDATA) {

        return MODBUS_EXCEPTION_ILLEGAL_DATA_VALUE;
      }
      return MODBUS_EXCEPTION_GATEWAY_TARGET; // no valid response
    }

    // -------------------------------------------------------------------------
    // Copies the values of a write request to the map, with a way back.
    // Does nothing for the other requests, nor outside of the map: then
    // modbus_reply() answers with the right exception.
    class MapWriter {
      public:
        MapWriter (modbus_mapping_t * map, const Request & req) :
          bits (nullptr), registers (nullptr) {
          const int start = req.startingAddress();

          switch (req.function()) {

            case WriteSingleCoil:
              if (selectBits (map, start, 1)) {

                bits[0] = req.coilValue() ? 1 : 0;
              }
              break;

            case WriteMultipleCoils:
              if (selectBits (map, start, req.quantity())) {

                for (size_t i = 0; i < oldBits.size(); i++) {

                  bits[i] = req.coilValue (i) ? 1 : 0;
                }
              }
              break;

            case WriteSingleRegister:
              if (selectRegisters (map, start, 1)) {

                registers[0] = req.registerValue();
              }
              break;

            case WriteMultipleRegisters:
              if (selectRegisters (map, start, req.quantity())) {

                req.registerValues (0, oldRegisters.size(), registers);
              }
              break;

            default:
              break;
          }
        }

        void rollback() {

          std::copy (oldBits.begin(), oldBits.end(), bits);
          std::copy (oldRegisters.begin(), oldRegisters.end(), registers);
        }

      private:
        bool selectBits (modbus_mapping_t * map, int start, int nb) {
          const int offset = start - map->start_bits;

          if (offset < 0 || nb < 1 || nb > MODBUS_MAX_WRITE_BITS || offset + nb > map->nb_bits) {

            return false;
          }
          bits = &map->tab_bits[offset];
          oldBits.assign (bits, bits + nb);
          return true;
        }

        bool selectRegisters (modbus_mapping_t * map, int start, int nb) {
          const int offset = start - map->start_registers;

          if (offset < 0 || nb < 1 || nb > MODBUS_MAX_WRITE_REGISTERS || offset + nb > map->nb_registers) {

            return false;
          }
          registers = &map->tab_registers[offset];
          oldRegisters.assign (registers, registers + nb);
          return true;
        }

        uint8_t * bits;
        uint16_t * registers;
        std::vector<uint8_t> oldBits;
        std::vector<uint16_t> oldRegisters;
    };
  }

  // ---------------------------------------------------------------------------
  //
  //                         Server Class
  //
  // ---------------------------------------------------------------------------

  // ---------------------------------------------------------------------------
  Server::Server (Server::Private &dd) : Device (dd) {}

  // ---------------------------------------------------------------------------
  Server::Server () :
    Device (*new Private (this)) {}

  // ---------------------------------------------------------------------------
  Server::Server (Net net, const std::string & connection,
                  const std::string & settings) : Server () {
    PIMP_D (Server);

    d->setBackend (net, connection, settings);
  }

  // ---------------------------------------------------------------------------
  Server::Server (const std::string & jsonfile,
                  const std::string & key) : Server () {
    PIMP_D (Server);

    d->setConfigFromFile (jsonfile, key);
  }

  // ---------------------------------------------------------------------------
  Server::~Server() {

    // std::cout << "-- ~Server --" << std::endl;
    terminate();
  }

  // ---------------------------------------------------------------------------
  void Server::close() {

    if (isOpen()) {

      terminate();
      Device::close();
    }
  }

  // ---------------------------------------------------------------------------
  int Server::poll (long timeout) {

    if (!isRunning() && isOpen()) {
      PIMP_D (Server);

      if (!d->receiveTask.valid()) {
        // starts the receiving thread
        d->receiveTask = std::async (std::launch::async, Server::Private::receive, d);
      }

      if (d->receiveTask.wait_for (std::chrono::milliseconds (timeout)) == std::future_status::ready) {

        // message received ?
        int rc = d->receiveTask.get();
        return d->task (rc);
      }
      return 0;
    }
    return -1;
  }

  // ---------------------------------------------------------------------------
  bool Server::hasSlave (int slaveAddr) const {
    PIMP_D (const Server);

    return d->slave.count (slaveAddr) > 0;
  }

  // ---------------------------------------------------------------------------
  BufferedSlave & Server::addSlave (int slaveAddr, Device * master) {
    PIMP_D (Server);

    if (isOpen()) {

      throw std::logic_error ("Unable to add slave when open !");
    }
    return *d->addSlave (slaveAddr, master);
  }

  // ---------------------------------------------------------------------------
  BufferedSlave & Server::slave (int slaveAddr) {
    PIMP_D (Server);

    return *d->slave.at (d->defaultSlave (slaveAddr));
  }

  // ---------------------------------------------------------------------------
  const BufferedSlave & Server::slave (int slaveAddr) const {
    PIMP_D (const Server);

    return *d->slave.at (d->defaultSlave (slaveAddr));
  }

  // ---------------------------------------------------------------------------
  BufferedSlave * Server::slavePtr (int slaveAddr) {
    PIMP_D (Server);
    int i = d->defaultSlave (slaveAddr);

    return hasSlave (i) ? d->slave.at (i).get() : nullptr;
  }

  // ---------------------------------------------------------------------------
  const BufferedSlave * Server::slavePtr (int slaveAddr) const {
    PIMP_D (const Server);
    int i = d->defaultSlave (slaveAddr);

    return hasSlave (i) ? d->slave.at (i).get() : nullptr;
  }

  // ---------------------------------------------------------------------------
  BufferedSlave & Server::operator[] (int slaveAddr) {
    PIMP_D (Server);

    return * d->slave.at (slaveAddr);
  }

  // ---------------------------------------------------------------------------
  const BufferedSlave & Server::operator[] (int slaveAddr) const {
    PIMP_D (const Server);

    return * d->slave.at (slaveAddr);
  }

  // ---------------------------------------------------------------------------
  bool Server::run () {

    if (!isRunning() && isOpen()) {
      PIMP_D (Server);

      // Fetch std::future object associated with promise
      std::future<void> running = d->stopDaemon.get_future();

      // Starting Thread & move the future object in lambda function by reference
      d->daemon = std::thread (&Private::loop, std::move (running), d);
    }
    return isRunning();
  }

  // ---------------------------------------------------------------------------
  void Server::terminate () {
    PIMP_D (Server);

    // Wakes up the receiving thread, on every system: closing or shutting down a
    // socket used by another thread only does it on Linux
    d->stopping = true;

    if (isRunning()) {

      // Set the value in promise
      d->stopDaemon.set_value();
      // Wait for thread to join
      d->daemon.join();
    }
  }

  // ---------------------------------------------------------------------------
  bool Server::isRunning() const {
    PIMP_D (const Server);

    return d->daemon.joinable();
  }

  // ---------------------------------------------------------------------------
  const std::map <int, std::shared_ptr<BufferedSlave>> & Server::slaves() const {
    PIMP_D (const Server);

    return d->slave;
  }

  // ---------------------------------------------------------------------------
  Message::Callback Server::messageCallback() const {
    PIMP_D (const Server);

    return d->messageCB;
  }

  // ---------------------------------------------------------------------------
  void Server::setMessageCallback (Message::Callback cb) {
    PIMP_D (Server);

    d->messageCB = cb;
  }

  // ---------------------------------------------------------------------------
  //
  //                         Server::Private Class
  //
  // ---------------------------------------------------------------------------

  // ---------------------------------------------------------------------------
  Server::Private::Private (Server * q) :
    Device::Private (q), sock (-1), stopping (false), req (0) {}

  // ---------------------------------------------------------------------------
  Server::Private::~Private() = default;

  // ---------------------------------------------------------------------------
  // virtual
  void Server::Private::setConfig (const nlohmann::json & config) {
    PIMP_Q (Server);

    Json::setConfig (q, config);
  }

  // ---------------------------------------------------------------------------
  // virtual
  void Server::Private::setBackend (Net net, const std::string & connection,
                                    const std::string & settings) {

    Device::Private::setBackend (net, connection, settings);
#if MODBUSPP_HAVE_RTU_MULTI_SLAVES
    if (net == Rtu) {
      modbus_rtu_set_recv_filter (ctx(), FALSE);
    }
#endif
  }

  // ---------------------------------------------------------------------------
  BufferedSlave * Server::Private::addSlave (int slaveAddr, Device * master) {

    if (modbus_set_slave (ctx(), slaveAddr) != 0) {
      std::ostringstream oss;

      oss << "Unable to add slave[" << slaveAddr << "]\n" << lastError();
      throw std::invalid_argument (oss.str());
    }

    std::shared_ptr<BufferedSlave> s;

    if (slave.count (slaveAddr)) {

      s = slave[slaveAddr];
      s->setDevice (master);
    }
    else {

      s = std::make_shared<BufferedSlave> (slaveAddr, master);
      slave[slaveAddr] = s;
    }
    return s.get();
  }

  // ---------------------------------------------------------------------------
  bool Server::Private::open() {
    bool isOk = false;

    stopping = false;

    switch (backend->net()) {

      case Tcp:
        sock = modbus_tcp_pi_listen (ctx(), 1);
        isOk = (sock != -1);
        break;

      case Rtu:
        isOk = Device::Private::open();

      default:
        break;
    }

    if (isOk && !req) {
      PIMP_Q (Server);

      req = std::make_shared<Request> (*q);
    }

    return isOk;
  }

  // ---------------------------------------------------------------------------
  void Server::Private::close() {

    if (backend->net() == Tcp) {

      if (sock != -1) {

#ifdef _WIN32
        ::closesocket (sock);
#else
        ::close (sock);
#endif
        sock = -1;
      }
    }
    Device::Private::close();
  }

  // ---------------------------------------------------------------------------
  int Server::Private::task (int rc) {
    PIMP_Q (Server);

    if (rc == -1 && errno != EMBBADCRC) {

      if (q->recoveryLink()) {

        if (backend->net() == Tcp && isConnected()) {

          // Only the client has left: keep listening, another one may already
          // be waiting for its connection to be accepted
          Device::Private::close();
          errno = 0;
          return 0;
        }

        close();
        if (open()) {

          errno = 0;
          rc = 0;
        }
        else {

          throw std::runtime_error ("Unable to recovery link !");
        }
      }
    }
    else if (rc > 0) {
      int id = req->slave();

      if (slave.count (id) > 0) {

        if (modbus_set_slave (ctx(), id) == 0) {
          int ret;
          BufferedSlave * slv = slave[id].get();

          const bool routed = slv->isOpen(); // there is a device behind this slave

          if (routed && !isRoutable (req->function())) {

            // The map alone would give a false answer
            replyException (id, MODBUS_EXCEPTION_ILLEGAL_FUNCTION);
            return 0;
          }

          // route the message to a possible device to copy its registers to the map.
          ret = slv->readFromDevice (req.get());
          if (ret < 0) {

            replyException (id, exceptionCode (errno));
            return 0;
          }

          if (slv->beforeReplyCallback()) {
            ret = slv->beforeReplyCallback() (req.get(), q);
            if (ret != 0) { // -1 error, 1 exit, 0 continue
              return ret;
            }
          }

          if (routed) {
            // route the message to the device to write its registers from the map,
            // before the reply: the client must know if it fails.
            MapWriter writer (slv->map(), *req);

            ret = slv->writeToDevice (req.get());
            if (ret < 0) {
              const int code = exceptionCode (errno);

              writer.rollback();
              replyException (id, code);
              return 0;
            }
          }

          LineSilence::wait (*backend);
          rc = modbus_reply (ctx(), req->adu(), rc, slv->map());
          LineSilence::sent (*backend, rc);
          if (rc >= 0 && slv->afterReplyCallback()) {

            ret = slv->afterReplyCallback() (req.get(), q);
            if (ret != 0) { // -1 error, 1 exit, 0 continue
              return ret;
            }
          }
        }
        rc = 0;
      }
      else {

        if (messageCB) {

          rc = messageCB (req.get(), q);
        }
      }
    }
    return rc;
  }

  // ---------------------------------------------------------------------------
  // Replies to the current request with an exception
  void Server::Private::replyException (int id, int code) {

    if (backend->net() == Rtu && id == Broadcast) {

      return; // nobody replies to a broadcast on a serial line
    }
    LineSilence::wait (*backend);
    LineSilence::sent (*backend, modbus_reply_exception (ctx(), req->adu(), code));
  }

  // ---------------------------------------------------------------------------
  // Waits for data, or a connection, on fd until the server stops.
  // Without limit if timeout_ms is 0.
  // returns 1 if fd is readable, 0 if the server is stopping, -1 on error
  int Server::Private::waitReadable (int fd, long timeout_ms) const {
    auto start = std::chrono::steady_clock::now();

    while (!stopping) {
      fd_set rset;
      struct timeval tv;

      FD_ZERO (&rset);
      FD_SET (fd, &rset);
      tv.tv_sec = 0;
      tv.tv_usec = 50000;

      int rc = ::select (fd + 1, &rset, NULL, NULL, &tv);
      if (rc > 0) {

        return 1;
      }
#ifndef _WIN32
      if (rc < 0 && errno != EINTR) {

        return -1;
      }
#else
      if (rc < 0) {

        errno = EBADF;
        return -1;
      }
#endif
      if (timeout_ms > 0 &&
          std::chrono::steady_clock::now() - start >= std::chrono::milliseconds (timeout_ms)) {

        errno = ETIMEDOUT;
        return -1;
      }
    }
    return 0;
  }

  // ---------------------------------------------------------------------------
  // static
  int Server::Private::receive (Private * d) {
    int rc;
    if ( (d->backend->net() == Tcp) && !d->isConnected()) {

      rc = d->waitReadable (d->sock, 0);
      if (rc <= 0) {

        return rc;
      }
      if (modbus_tcp_pi_accept (d->ctx(), &d->sock) < 0) {

        return -1;
      }
    }
#ifdef _WIN32
    // A serial port is not a socket on Windows
    if (d->backend->net() == Tcp)
#endif
    {
      uint32_t sec = 0, usec = 0;

      modbus_get_indication_timeout (d->ctx(), &sec, &usec);
      rc = d->waitReadable (modbus_get_socket (d->ctx()), sec * 1000L + (usec + 999) / 1000);
      if (rc <= 0) {

        return rc;
      }
    }
    d->req->clear();
    rc = modbus_receive (d->ctx(), d->req->adu());
    LineSilence::received (*d->backend);
    if (rc > 0) {

      d->req->setAduSize (rc);
    }
    return rc;
  }

  // ---------------------------------------------------------------------------
  // static
  void Server::Private::loop (std::future<void> run, Private * d) {
    int rc = 0;

    // receive() waits for the next request, a pause is only needed after an error
    // that could come back at once
    while (run.wait_for (std::chrono::milliseconds (rc < 0 ? 100 : 0)) == std::future_status::timeout) {

      rc = d->receive (d);
      rc = d->task (rc);
    }
  }
  // ---------------------------------------------------------------------------
  //
  //                         Modbus::Json Namespace
  //
  // ---------------------------------------------------------------------------
  namespace Json {

    // -------------------------------------------------------------------------
    void setConfig (Server * srv, const nlohmann::json & j) {

      setConfig (reinterpret_cast<Device *> (srv), j);
      if (j.contains ("slaves")) {

        auto slaves = j["slaves"];
        for (const auto & config : slaves) {

          auto id = config["id"].get<int>();
          BufferedSlave & slv = srv->addSlave (id);
          setConfig (&slv, config);
        }
      }
    }
  }
}

/* ========================================================================== */
