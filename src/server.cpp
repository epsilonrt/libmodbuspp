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
#include "config.h"

using json = nlohmann::json;

namespace Modbus {

  // ---------------------------------------------------------------------------
  // Returns true if the error means that the link itself is lost, and not only
  // that a message is damaged or missing
  static bool isLinkError (Net net, int error) {

    if (net == Rtu) {

      return error != ETIMEDOUT && error < MODBUS_ENOBASE;
    }
    return error != EMBBADCRC;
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
        d->stopping = false;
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

      // A promise is only used once, and the server may run several times
      d->stopDaemon = std::promise<void>();
      // Fetch std::future object associated with promise
      std::future<void> running = d->stopDaemon.get_future();

      d->stopping = false;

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
    d->acceptSlaves();
  }

  // ---------------------------------------------------------------------------
  //
  //                         Server::Private Class
  //
  // ---------------------------------------------------------------------------

  // ---------------------------------------------------------------------------
  Server::Private::Private (Server * q) :
    Device::Private (q), sock (-1), stopping (false), lost (false), req (0),
    messageCB (0) {}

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

    switch (backend->net()) {

      case Tcp:
        sock = modbus_tcp_pi_listen (ctx(), 1);
        isOk = (sock != -1);
        break;

      case Rtu:
        acceptSlaves();
        isOk = Device::Private::open();
        break;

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

    if (rc == -1 && isLinkError (backend->net(), errno)) {

      if (q->recoveryLink()) {

        if (backend->net() == Tcp && isConnected()) {

          // Only the client has left: keep listening, another one may already
          // be waiting for its connection to be accepted
          Device::Private::close();
          errno = 0;
          return 0;
        }

        // If it fails, receive() waits before the next attempt
        close();
        lost = !open();
        if (!lost) {

          errno = 0;
          rc = 0;
        }
      }
    }
    else if (rc > 0) {
      int id = req->slave();

      if (slave.count (id) > 0) {

        if (modbus_set_slave (ctx(), id) == 0) {
          int ret;
          BufferedSlave * slv = slave[id].get();

          if (slv->beforeReplyCallback()) {
            ret = slv->beforeReplyCallback() (req.get(), q);
            if (ret != 0) { // -1 error, 1 exit, 0 continue
              return ret;
            }
          }

          if (slv->device()) {

            // There is a device behind this slave: it answers
            rc = forward (slv->device(), rc);
          }
          else {

            rc = modbus_reply (ctx(), req->adu(), rc, slv->map());
          }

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
  // Forwards the current request, of length rc, to the device and its response
  // to the client. libmodbus replies with an exception if the device fails.
  int Server::Private::forward (Device * dev, int rc) {

    if (!dev->isOpen() && !reopen (dev)) {

      modbus_reply_exception (ctx(), req->adu(), MODBUS_EXCEPTION_GATEWAY_PATH);
      return -1;
    }

    // Forgets the response that a slave would have sent too late
    dev->flush();

    // In recovery mode, libmodbus tries until the link is back: the client and
    // close() would wait too. Here, the link is opened again by reopen().
    modbus_t * link = dev->backend().context();
    modbus_set_error_recovery (link, MODBUS_ERROR_RECOVERY_NONE);

    errno = 0;
    rc = modbus_proxy (ctx(), link, req->adu(), rc);
    int error = errno;

    if (dev->recoveryLink()) {

      modbus_set_error_recovery (link, MODBUS_ERROR_RECOVERY_LINK);
    }
    errno = error;
    if (rc < 0 && errno != ETIMEDOUT && errno < MODBUS_ENOBASE) {

      reopen (dev); // for the next request
    }
    return rc;
  }

  // ---------------------------------------------------------------------------
  // Opens the link to the slaves again, if the user has asked for it
  bool Server::Private::reopen (Device * dev) {

    PIMP_Q (Server);

    if (!dev->recoveryLink() && !q->recoveryLink()) {

      return false;
    }
    dev->close();
    return dev->open();
  }

  // ---------------------------------------------------------------------------
  // Gives to libmodbus the addresses of the slaves: it ignores the exchanges of
  // the others. The message callback is for the slaves that are not declared, so
  // it needs all the addresses.
  void Server::Private::acceptSlaves() {

    if (backend && backend->net() == Rtu) {
      std::vector<uint8_t> ids;

      if (messageCB) {

        for (int id = 1; id <= 255; id++) {
          ids.push_back (static_cast<uint8_t> (id));
        }
      }
      else {

        for (const auto & s : slave) {
          ids.push_back (static_cast<uint8_t> (s.first));
        }
      }
      modbus_rtu_set_accepted_slaves (ctx(), ids.data(), static_cast<int> (ids.size()));
    }
  }

  // ---------------------------------------------------------------------------
  // Returns false if the server is stopping
  bool Server::Private::pause (long ms) const {

    for (; ms > 0 && !stopping; ms -= 50) {

      std::this_thread::sleep_for (std::chrono::milliseconds (50));
    }
    return !stopping;
  }

  // ---------------------------------------------------------------------------
  // Waits for data, or a connection, on fd until the server stops.
  // Without limit if timeout_ms is 0.
  // returns 1 if fd is readable, 0 if the server is stopping, -1 on error
  int Server::Private::waitReadable (int fd, long timeout_ms) {
    auto start = std::chrono::steady_clock::now();

    while (!stopping) {
      int rc;

#ifdef _WIN32
      if (backend->net() == Rtu) {

        // A serial port is not a socket on Windows
        rc = modbus_rtu_wait_readable (ctx(), 50);
      }
      else
#endif
      {
        fd_set rset;
        struct timeval tv;

        FD_ZERO (&rset);
        FD_SET (fd, &rset);
        tv.tv_sec = 0;
        tv.tv_usec = 50000;

        rc = ::select (fd + 1, &rset, NULL, NULL, &tv);
      }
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

    if (d->lost) {

      if (!d->pause (1000)) {

        return 0;
      }
      errno = EBADF; // so that task() tries again
      return -1;
    }
    if ( (d->backend->net() == Tcp) && !d->isConnected()) {

      rc = d->waitReadable (d->sock, 0);
      if (rc <= 0) {

        return rc;
      }
      if (modbus_tcp_pi_accept (d->ctx(), &d->sock) < 0) {

        return -1;
      }
    }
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
      if (rc < 0 && !isLinkError (d->backend->net(), errno)) {

        rc = 0; // damaged message, the client will repeat its request
      }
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
