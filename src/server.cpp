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
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>
#ifdef _WIN32
# include <winsock2.h>
# include <ws2tcpip.h>
#else
# include <sys/select.h>
# include <sys/socket.h>
# include <netdb.h>
# include <fcntl.h>
# include <unistd.h>
#endif
#include "server_p.h"
#include "trace_p.h"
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
  // Address and port of the other end of a TCP connection, without any request
  // to a name server
  static std::string peerName (int fd) {
    struct sockaddr_storage a;
    socklen_t len = sizeof (a);
    char host[NI_MAXHOST], port[NI_MAXSERV];

    if (::getpeername (fd, reinterpret_cast<struct sockaddr *> (&a), &len) != 0 ||
        ::getnameinfo (reinterpret_cast<struct sockaddr *> (&a), len, host, sizeof (host),
                       port, sizeof (port), NI_NUMERICHOST | NI_NUMERICSERV) != 0) {

      return "unknown client";
    }
    std::string name (host);
    if (name.compare (0, 7, "::ffff:") == 0 && name.find ('.') != std::string::npos) {

      name.erase (0, 7); // an IPv4 client of an IPv6 socket
    }
    return (name.find (':') == std::string::npos ? name : "[" + name + "]") + ":" + port;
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
      PIMP_D (Server);
      d->lostLinks.clear();
      d->events.clear();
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
        const Private::Received received = d->receiveTask.get();
        errno = received.error;
        const int rc = d->task (received.rc);
        const int error = errno;
        d->dispatchEvents();
        errno = error;
        return rc;
      }
      d->dispatchEvents();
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

      if (d->daemon.joinable()) {

        d->daemon.join(); // a callback had called terminate()
      }
      d->stopping = false;
      d->running = true;
      try {

        d->daemon = std::thread (&Private::loop, d);
      }
      catch (...) {

        d->running = false;
        throw;
      }
    }
    return isRunning();
  }

  // ---------------------------------------------------------------------------
  void Server::terminate () {
    PIMP_D (Server);

    // Wakes up the receiving thread, on every system: closing or shutting down a
    // socket used by another thread only does it on Linux
    d->stopping = true;

    if (d->receiveTask.valid()) {

      // poll() was used: the sockets must not be closed under the receiving thread
      d->receiveTask.wait();
      d->receiveTask = std::future<Private::Received>();
    }

    // A callback cannot wait for its own thread: loop() returns after this
    // callback, and the next call to terminate(), run() or open() joins it
    if (d->daemonId != std::this_thread::get_id() && d->daemon.joinable()) {

      d->daemon.join();
    }
  }

  // ---------------------------------------------------------------------------
  bool Server::isRunning() const {
    PIMP_D (const Server);

    return d->running;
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
  void Server::setMaxClients (int max) {
    PIMP_D (Server);

    if (isOpen()) {

      throw std::logic_error ("Unable to set the maximum number of clients when open !");
    }
    if (max < 1 || max > Private::MaxClientsLimit) {
      std::ostringstream oss;

      oss << "The maximum number of clients must be between 1 and "
          << static_cast<int> (Private::MaxClientsLimit) << ", not " << max;
      throw std::invalid_argument (oss.str());
    }
    d->maxClients = max;
  }

  // ---------------------------------------------------------------------------
  int Server::maxClients() const {
    PIMP_D (const Server);

    return d->maxClients;
  }

  // ---------------------------------------------------------------------------
  void Server::setEventHandler (ServerEventHandler handler) {
    PIMP_D (Server);

    if (isOpen()) {

      throw std::logic_error ("Unable to set the event handler when open !");
    }
    d->eventHandler = handler;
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
    Device::Private (q), sock (-1), connected (0), next (0), maxClients (8), clientLost (false),
    stopping (false), lost (false), req (0), daemonId (std::thread::id()), running (false),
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
  void Server::Private::checkConfig (const nlohmann::json & config,
                                     std::vector<std::string> & warnings) const {

    Json::checkDevice (config, { "slaves", "max-clients" }, "", warnings);
    Json::checkSlaves (config, "", warnings);
  }

  // ---------------------------------------------------------------------------
  // virtual
  void Server::Private::setBackend (Net net, const std::string & connection,
                                    const std::string & settings) {

    Device::Private::setBackend (net, connection, settings);
  }

  // ---------------------------------------------------------------------------
  BufferedSlave * Server::Private::addSlave (int slaveAddr, Device * master) {

    if (! backend) {

      throw std::runtime_error ("Backend not set !");
    }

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

    if (daemonId != std::this_thread::get_id() && daemon.joinable()) {

      daemon.join(); // a callback had called close()
    }

    switch (backend->net()) {

      case Tcp:
        sock = modbus_tcp_pi_listen (ctx(), maxClients);
        isOk = (sock != -1);
        break;

      case Rtu:
        acceptSlaves();
        isOk = Device::Private::open();
        break;

      default:
        break;
    }

#ifndef _WIN32
    if (isOk) {
      const int fd = backend->net() == Tcp ? sock : modbus_get_socket (ctx());

      if (fd >= FD_SETSIZE) {

        // select() cannot wait for this descriptor, it would write out of its set
        close();
        errno = EMFILE;
        isOk = false;
      }
    }
#endif

    if (isOk && !req) {
      PIMP_Q (Server);

      req = std::make_shared<Request> (*q);
    }

    return isOk;
  }

  // ---------------------------------------------------------------------------
  void Server::Private::close() {

    if (backend->net() == Tcp) {

      while (!clients.empty()) {

        dropClient (clients.size() - 1, "the server is closed");
      }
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
  // virtual
  bool Server::Private::isConnected() const {

    // The receiving thread changes the socket of the context for each client
    return backend->net() == Tcp ? connected > 0 : Device::Private::isConnected();
  }

  // ---------------------------------------------------------------------------
  int Server::Private::task (int rc) {
    PIMP_Q (Server);

    if (rc == -1 && clientLost) {

      // Only this client has left, the server still listens to the others.
      // Without recovery-link, the program is told by poll().
      clientLost = false;
      if (q->recoveryLink()) {

        errno = 0;
        rc = 0;
      }
    }
    else if (rc == -1 && isLinkError (backend->net(), errno)) {

      const int error = errno;

      linkLost (q, modbus_strerror (error));
      errno = error;
      if (q->recoveryLink()) {

        // If it fails, receive() waits before the next attempt
        close();
        lost = !open();
        if (!lost) {

          linkRestored (q);
          errno = 0;
          rc = 0;
        }
      }
    }
    else if (rc > 0) {
      const auto it = slave.find (req->slave());

      if (it != slave.end()) {

        rc = reply (it->second.get(), rc);
      }
      else {

        if (backend->net() == Rtu && req->slave() == Broadcast) {

          broadcast (rc);
        }
        if (messageCB) {

          rc = messageCB (req.get(), q);
        }
      }
    }
    return rc;
  }

  // ---------------------------------------------------------------------------
  // The slave slv executes the current request, of length rc, and answers
  // returns 0, or the value of the callback that stopped the processing
  int Server::Private::reply (BufferedSlave * slv, int rc) {
    PIMP_Q (Server);
    const int id = req->slave();

    if (modbus_set_slave (ctx(), id) == 0) {
      int ret;

      if (slv->beforeReplyCallback()) {

        try {

          ret = slv->beforeReplyCallback() (req.get(), q);
        }
        catch (...) {

          // The client must not wait for a response that will never come
          if (! (backend->net() == Rtu && id == Broadcast)) {

            modbus_reply_exception (ctx(), req->adu(), MODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE);
          }
          throw;
        }
        if (ret != 0 || !isOpen) { // -1 error, 1 exit, 0 continue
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
    return 0;
  }

  // ---------------------------------------------------------------------------
  // RTU: a write request to the address 0 is for all the slaves, without response.
  // It is not forwarded to the slaves of the masters of a router.
  void Server::Private::broadcast (int rc) {

    switch (req->function()) {
      case WriteSingleCoil:
      case WriteSingleRegister:
      case WriteMultipleCoils:
      case WriteMultipleRegisters:
      case MaskWriteRegister:
        for (const auto & s : slave) {

          if (! s.second->device()) {

            reply (s.second.get(), rc);
          }
        }
        break;

      default: // nothing to do without response
        break;
    }
  }

  // ---------------------------------------------------------------------------
  // Forwards the current request, of length rc, to the device and its response
  // to the client. libmodbus replies with an exception if the device fails.
  int Server::Private::forward (Device * dev, int rc) {

    if (!dev->isOpen() && !reopen (dev)) {

      // Without the name of the link, which the event already gives
      const std::string prefix = linkName (dev->backend()) + ": ";
      std::string reason = dev->openError();

      if (reason.compare (0, prefix.size(), prefix) == 0) {

        reason.erase (0, prefix.size());
      }
      linkLost (dev, reason);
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
    if (rc < 0 && error != ETIMEDOUT && error < MODBUS_ENOBASE) {

      // The error may also be that of the client, if it did not wait for its response
      if (!currentClientHasLeft()) {

        linkLost (dev, modbus_strerror (error));
      }
      if (reopen (dev)) { // for the next request

        linkRestored (dev);
      }
    }
    else {

      linkRestored (dev);
    }
    errno = error;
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
  // Returns true if the TCP client of the current request has closed its connection
  bool Server::Private::currentClientHasLeft () const {

    if (backend->net() != Tcp) {

      return false;
    }
    const int fd = modbus_get_socket (ctx());
    struct timeval tv = { 0, 0 };
    fd_set rset;
    char b;

    FD_ZERO (&rset);
    FD_SET (fd, &rset);
    return ::select (fd + 1, &rset, NULL, NULL, &tv) == 1 && ::recv (fd, &b, 1, MSG_PEEK) <= 0;
  }

  // ---------------------------------------------------------------------------
  // The handler is called at once by the thread of run(). With poll(), this may be
  // the receiving thread: the event waits for the program.
  void Server::Private::notify (ServerEvent::Type type, const std::string & name,
                                const std::string & reason) {

    if (!eventHandler || stopping) {

      return;
    }
    {
      std::lock_guard<std::mutex> lock (eventsMutex);

      events.push_back ({ type, name, reason });
    }
    if (daemonId == std::this_thread::get_id()) {

      dispatchEvents();
    }
  }

  // ---------------------------------------------------------------------------
  void Server::Private::dispatchEvents () {
    std::deque<ServerEvent> list;
    {
      std::lock_guard<std::mutex> lock (eventsMutex);

      list.swap (events);
    }
    for (const auto & e : list) {

      try {

        eventHandler (e);
      }
      catch (...) {}
    }
  }

  // ---------------------------------------------------------------------------
  // Tells only once that a link is lost, and then that it is restored
  void Server::Private::linkLost (Device * dev, const std::string & reason) {

    if (lostLinks.insert (dev).second) {

      notify (ServerEvent::LinkLost, linkName (dev->backend()), reason);
    }
  }

  // ---------------------------------------------------------------------------
  void Server::Private::linkRestored (Device * dev) {

    if (lostLinks.erase (dev) > 0) {

      notify (ServerEvent::LinkRestored, linkName (dev->backend()));
    }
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
  // Waits for data on the serial port fd until the server stops.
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
  // Waits for a request from a TCP client until the server stops, and accepts the
  // new clients. The clients are served in turn, one request at a time.
  // returns 1 if the context is ready to receive the request of clients[next - 1],
  // 0 if the server is stopping, -1 on error (of a client if clientLost is set)
  int Server::Private::waitClient () {
    uint32_t sec = 0, usec = 0;

    modbus_get_indication_timeout (ctx(), &sec, &usec);
    const std::chrono::milliseconds idle (sec * 1000L + (usec + 999) / 1000);
    modbus_get_byte_timeout (ctx(), &sec, &usec);
    // Between two pieces of the same request
    std::chrono::milliseconds pieces (sec * 1000L + (usec + 999) / 1000);
    if (pieces.count() == 0) {

      pieces = idle;
    }

    while (!stopping) {
      fd_set rset;
      struct timeval tv;
      int highest = sock;
      bool partial = false;

      FD_ZERO (&rset);
      FD_SET (sock, &rset);
      for (const auto & c : clients) {

        if (c.received > 0) {

          partial = true; // select() would return at once, until the end of its request
          continue;
        }
        FD_SET (c.sock, &rset);
        if (c.sock > highest) {

          highest = c.sock;
        }
      }
      tv.tv_sec = 0;
      tv.tv_usec = partial ? 5000 : 50000;

      int rc = ::select (highest + 1, &rset, NULL, NULL, &tv);
      if (rc < 0) {

#ifdef _WIN32
        errno = EBADF;
#else
        if (errno == EINTR) {

          continue;
        }
#endif
        return -1;
      }

      std::vector<bool> waiting;
      for (const auto & c : clients) {

        waiting.push_back (c.received > 0 || (rc > 0 && FD_ISSET (c.sock, &rset)));
      }

      if (rc > 0 && FD_ISSET (sock, &rset)) {

        acceptClient (waiting);
        continue;
      }

      const auto now = std::chrono::steady_clock::now();
      for (size_t n = 0; n < clients.size(); n++) {
        const size_t i = (next + n) % clients.size();

        const char * reason = "silent for too long";

        if (waiting[i]) {
          Client & c = clients[i];
          size_t received = 0;

          if (! isComplete (c.sock, received)) {

            // The others do not wait for the end of this request
            if (received != c.received) {

              c.received = received;
              c.last = now;
            }
            if (pieces.count() == 0 || now - c.last < pieces) {

              continue;
            }
            dropClient (i, "incomplete request");
            clientLost = true;
            errno = ETIMEDOUT;
            return -1;
          }

          fd_set wset;

          FD_ZERO (&wset);
          FD_SET (clients[i].sock, &wset);
          tv.tv_sec = 0;
          tv.tv_usec = 0;
          if (::select (clients[i].sock + 1, NULL, &wset, NULL, &tv) == 1) {

            c.last = now;
            c.received = 0;
            next = i + 1;
            modbus_set_socket (ctx(), clients[i].sock);
            return 1;
          }
          // It does not read its responses: sending one more would block the
          // server, and all the other clients
          reason = "does not read its responses";
        }
        else if (idle.count() == 0 || now - clients[i].last < idle) {

          continue;
        }
        dropClient (i, reason);
        clientLost = true;
        errno = ETIMEDOUT;
        return -1;
      }
    }
    return 0;
  }

  // ---------------------------------------------------------------------------
  // Looks at the bytes sent by a TCP client, without reading them.
  // returns true if modbus_receive() can read a request without waiting, or if
  // the client has left, false if the request is not complete
  bool Server::Private::isComplete (int fd, size_t & received) const {
    const size_t header = 7; // MBAP, with the slave address
    uint8_t b[MODBUS_TCP_MAX_ADU_LENGTH];
    const int rc = static_cast<int> (::recv (fd, reinterpret_cast<char *> (b), sizeof (b), MSG_PEEK));

    received = rc > 0 ? rc : 0;
    if (rc <= 0) {

      return true;
    }
    if (received <= header) {

      return false;
    }

    // libmodbus does not use the length of the header, but computes it with the
    // function: some clients give a wrong one, and are served nevertheless
    const uint8_t * pdu = &b[header];
    size_t length = 1;
    if (pdu[0] <= WriteSingleRegister) {

      length += 4;
    }
    else if (pdu[0] == WriteMultipleCoils || pdu[0] == WriteMultipleRegisters) {

      length += 5;
    }
    else if (pdu[0] == MaskWriteRegister) {

      length += 6;
    }
    else if (pdu[0] == ReadWriteMultipleRegisters) {

      length += 9;
    }
    if (received < header + length) {

      return false;
    }
    if (length == 6 || length == 10) {

      length += pdu[length - 1]; // byte count
    }
    length += header;
    if (length > sizeof (b)) {

      return true; // libmodbus refuses it without waiting
    }

    // The bytes that libmodbus does not read, see skipExtraBytes()
    const size_t announced = 6 + (b[4] << 8) + b[5];
    if (announced > length && announced <= sizeof (b)) {

      length = announced;
    }
    return received >= length;
  }

  // ---------------------------------------------------------------------------
  // Removes the end of the current request, if libmodbus has not read all of it:
  // these bytes would be taken for the beginning of the next one
  void Server::Private::skipExtraBytes (int received) {
    const int length = 6 + (req->adu() [4] << 8) + req->adu() [5];

    if (length > received && length <= MODBUS_TCP_MAX_ADU_LENGTH) {
      char b[MODBUS_TCP_MAX_ADU_LENGTH];

      // They have already arrived, see isComplete()
      ::recv (modbus_get_socket (ctx()), b, length - received, 0);
    }
  }

  // ---------------------------------------------------------------------------
  // Accepts a new client. If there are too many, it takes the place of the one
  // that has been silent for the longest time: a client may have disappeared
  // without closing its connection. waiting[i] is true if clients[i] has sent
  // something that is not read yet.
  void Server::Private::acceptClient (const std::vector<bool> & waiting) {
    const int current = modbus_get_socket (ctx());
    const int fd = modbus_tcp_pi_accept (ctx(), &sock);

    if (fd < 0) {

      // The client has already left, or the system lacks resources: the
      // listening socket is still valid
      modbus_set_socket (ctx(), current);
      pause (50);
      return;
    }
#ifdef SO_NOSIGPIPE
    // macOS: a client that leaves must not stop the program
    int enable = 1;
    ::setsockopt (fd, SOL_SOCKET, SO_NOSIGPIPE, &enable, sizeof (enable));
#endif

    if (clients.size() >= static_cast<size_t> (maxClients)) {
      size_t oldest = 0;

      for (size_t i = 1; i < clients.size(); i++) {

        if (waiting[i] != waiting[oldest] ? waiting[oldest] :
            clients[i].last < clients[oldest].last) {

          oldest = i;
        }
      }
      dropClient (oldest, "too many clients");
    }
    clients.push_back ({ fd, std::chrono::steady_clock::now(), 0, peerName (fd) });
    connected = clients.size();
    notify (ServerEvent::ClientConnected, clients.back().name);
    modbus_set_socket (ctx(), fd);
  }

  // ---------------------------------------------------------------------------
  // Closes the connection of a client
  void Server::Private::dropClient (size_t index, const std::string & reason) {
    const std::string name = clients.at (index).name;

    modbus_set_socket (ctx(), clients.at (index).sock);
    Device::Private::close();
    clients.erase (clients.begin() + index);
    connected = clients.size();
    if (next > index) {

      next--;
    }
    modbus_set_socket (ctx(), clients.empty() ? -1 : clients.back().sock);
    notify (ServerEvent::ClientDisconnected, name, reason);
  }

  // ---------------------------------------------------------------------------
  // static
  Server::Private::Received Server::Private::receive (Private * d) {
    const int rc = d->receiveRequest();

    return { rc, rc < 0 ? errno : 0 };
  }

  // ---------------------------------------------------------------------------
  // Waits for the next request.
  // returns its length, 0 if the server is stopping, -1 on error
  int Server::Private::receiveRequest () {
    int rc;

    if (lost) {

      if (!pause (1000)) {

        return 0;
      }
      errno = EBADF; // so that task() tries again
      return -1;
    }
    if (backend->net() == Tcp) {

      rc = waitClient();
      if (rc <= 0) {

        return rc;
      }
      errno = 0; // not always set by libmodbus on Windows
    }
    else {
      uint32_t sec = 0, usec = 0;

      modbus_get_indication_timeout (ctx(), &sec, &usec);
      rc = waitReadable (modbus_get_socket (ctx()), sec * 1000L + (usec + 999) / 1000);
      if (rc <= 0) {

        return rc;
      }
    }
    req->clear();
    rc = modbus_receive (ctx(), req->adu());
    if (rc > 0) {

      if (backend->net() == Tcp) {

        skipExtraBytes (rc);
      }
      req->setAduSize (rc);
    }
    else if (rc < 0 && backend->net() == Tcp) {

      // The client has left, or its next bytes would not be understood
      int error = errno ? errno : ECONNRESET;

      dropClient (next > 0 ? next - 1 : 0, error == ECONNRESET ?
                  "closed by the client" : modbus_strerror (error));
      clientLost = true;
      errno = error;
    }
    return rc;
  }

  // ---------------------------------------------------------------------------
  // static
  void Server::Private::loop (Private * d) {

    d->daemonId = std::this_thread::get_id();
    while (! d->stopping) {

      // receive() waits for the next request
      int rc = d->receiveRequest();
      if (rc < 0 && (d->clientLost || !isLinkError (d->backend->net(), errno))) {

        rc = 0; // a client has left, or will repeat its damaged request
        d->clientLost = false;
      }
      try {

        rc = d->task (rc);
      }
      catch (const std::exception & e) {

        // An exception that leaves a thread stops the whole program
        trace (TraceError, std::string ("libmodbuspp: exception in a server callback: ") + e.what());
        rc = 0;
      }
      catch (...) {

        trace (TraceError, "libmodbuspp: exception in a server callback");
        rc = 0;
      }
      if (rc < 0) {

        d->pause (100); // an error that could come back at once
      }
    }
    d->daemonId = std::thread::id();
    d->running = false; // the last access to d: another thread may start it again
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

      int max;
      if (get (j, "max-clients", max)) {

        srv->setMaxClients (max);
      }
      forEach (j, "slaves", [srv] (const nlohmann::json & config) {

        setConfig (& srv->addSlave (get<int> (config, "id")), config);
      });
    }
  }
}

/* ========================================================================== */
