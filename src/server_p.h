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

#include <atomic>
#include <chrono>
#include <deque>
#include <map>
#include <future>
#include <mutex>
#include <set>
#include <thread>
#include <vector>
#include <modbuspp/server.h>
#include "device_p.h"

namespace Modbus {

  class Server::Private : public Device::Private {

    public:
      Private (Server * q);
      virtual ~Private();
      virtual void setBackend (Net net, const std::string & connection,
                               const std::string & settings);
      virtual void setConfig (const nlohmann::json & config);
      virtual void checkConfig (const nlohmann::json & config,
                                std::vector<std::string> & warnings) const;

      virtual bool open();
      virtual void close();
      virtual bool isConnected() const;
      int task (int rc);
      int forward (Device * dev, int rc);
      void acceptSlaves();
      bool reopen (Device * dev);
      bool pause (long ms) const;

      BufferedSlave * addSlave (int slaveAddr, Device * master);

      // Result of the receiving thread, which has its own errno
      struct Received {
        int rc;
        int error;
      };

      static void loop (Private * d);
      static Received receive (Private * d);
      int receiveRequest ();
      int waitReadable (int fd, long timeout_ms);
      int waitClient ();
      bool isComplete (int fd, size_t & received) const;
      void skipExtraBytes (int received);
      void broadcast (int rc);
      int reply (BufferedSlave * slv, int rc);
      void acceptClient (const std::vector<bool> & waiting);
      void dropClient (size_t index, const std::string & reason);
      bool currentClientHasLeft () const;

      // Events
      void notify (ServerEvent::Type type, const std::string & name,
                   const std::string & reason = std::string());
      void dispatchEvents ();
      void linkLost (Device * dev, const std::string & reason);
      void linkRestored (Device * dev);

      // A connected TCP client. The context of libmodbus only knows the socket of
      // the client being served.
      struct Client {
        int sock;
        std::chrono::steady_clock::time_point last; // connection or last bytes
        size_t received; // bytes of a request that is not complete yet
        std::string name; // address and port
      };
      static const int MaxClientsLimit = 60; // 64 sockets in a fd_set on Windows

      int sock; // listening socket
      std::vector<Client> clients; // only for the receiving thread
      std::atomic<size_t> connected; // number of clients, for the other threads
      size_t next; // the first client to look at, so that each one has its turn
      int maxClients;
      bool clientLost; // the last error only concerns a client, already removed
      std::atomic<bool> stopping; // asks the receiving thread to return
      bool lost; // the link could not be opened again
      std::shared_ptr<Request> req;
      std::map <int, std::shared_ptr<BufferedSlave>> slave;
      std::future<Received> receiveTask;
      std::thread daemon;
      std::atomic<std::thread::id> daemonId; // while daemon runs, set by itself
      std::atomic<bool> running; // loop() has not returned yet
      Message::Callback messageCB;
      ServerEventHandler eventHandler;
      std::deque<ServerEvent> events; // not given to eventHandler yet
      std::mutex eventsMutex; // for events: the receiving thread adds some
      std::set<Device *> lostLinks; // already told, the server itself or its masters

      PIMP_DECLARE_PUBLIC (Server)
  };
}

/* ========================================================================== */
