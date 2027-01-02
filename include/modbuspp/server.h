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
#include <string>
#include <modbuspp/master.h>
#include <modbuspp/bufferedslave.h>

namespace Modbus {

  /**
   * @brief Something that happened to a link of a server or of a router
   * @sa Server::setEventHandler()
   */
  struct ServerEvent {
    enum Type {
      ClientConnected, ///< a TCP client is connected
      ClientDisconnected, ///< a TCP client has left, or was disconnected by the server
      LinkLost, ///< the link of the server, or of a master of the router, is lost
      LinkRestored ///< this link works again
    };
    Type type; ///< kind of event
    /// Address and port of the client, serial port, or host and port of the link
    std::string name;
    std::string reason; ///< in English, may be empty
  };

  /**
   * @brief Function that receives the events of a server
   */
  typedef std::function<void (const ServerEvent & event)> ServerEventHandler;

  /**
    * @class Server
    * @brief Server connected to Modbus (Server)
    *
    * The Modbus slave is waiting for request from Modbus Masters (clients) and
    * must answer when it is concerned by the request.
    *
    * To use, simply perform the following actions:
    *
    * @code
       // instantiate a variable by choosing the network and the parameters to connect to it
       Server srv (net, connection, settings);

       // Adding a new slave to the server
       BufferedSlave & slv = srv.addSlave (10);

       // Adding Input registers block to this slave
       slv.setBlock (InputRegister, 8);

       // open the communication
       srv.open ();
       for (;;) {
         now = time (nullptr);
         if (now > before) {
           before = now;
           // .....
           // update the input registers
           slv.writeInputRegisters (1, mb_time, 8);
         }
         srv.poll (100);
       }
    * @endcode
    *
    * @example server/clock-server/main.cpp
    * @example server/clock-server-json/main.cpp
    * @example server/simple-server-json/main.cpp
    * @example server/callback-server-json/main.cpp
    *
    * @author Pascal JEAN, aka epsilonrt
    * @copyright GNU Lesser General Public License
    */
  class Server : public Device {

    public:
      /**
       * @brief Constructor
       *
       * Constructs a Modbus master for the @b net network.
       *
       * For the Tcp backend :
       * - @b connection specifies the host name or IP
       * address of the host to connect to, eg. "192.168.0.5" , "::1" or
       * "server.com". "*" can be used to listen on all the addresses in server mode
       * (on Linux, IPv4 only: use "::" for IPv4 and IPv6),
       * - @b settings is the service name/port number to connect to.
       * To use the default Modbus port use the string "502". On many Unix
       * systems, it’s convenient to use a port number greater than or equal
       * to 1024 because it’s not necessary to have administrator privileges.
       * .
       *
       * For the Rtu backend :
       * - @b connection specifies the name of the serial port handled by the
       *  OS, eg. "/dev/ttyS0" or "/dev/ttyUSB0",
       * - @b settings specifies communication settings as a string in the
       *  format BBBBPS. BBBB specifies the baud rate of the communication, PS
       *  specifies the parity and the bits of stop.
       *
       *  According to Modbus RTU specifications :
       *    - the possible combinations for PS are E1, O1 and N2. N1, E2 and O2
       *      are used if they are written, but do not follow the specifications.
       *    - the number of bits of data must be 8, also there is no possibility
       *      to change this setting
       *    .
       * .
       *
       * An exception std::invalid_argument is thrown if one of the parameters
       * is incorrect.
       */
      Server (Net net, const std::string & connection,
              const std::string & settings);

      /**
       * @brief constructor from a JSON file
       *
       * The file describes the configuration to apply, its format is as follows:
       *
       * @code
            {
              "modbuspp-server": {
                "mode": "tcp",
                "connection": "localhost",
                "settings": "1502",
                "recovery-link": true,
                "debug": true,
                "response-timeout": 500,
                "byte-timeout": 500,
                "slaves": [
                  {
                    "id": 33,
                    "pdu-adressing": false,
                    "blocks": [
                      {
                        "table": "input-register",
                        "starting-address": 1,
                        "quantity": 6
                      },
                      {
                        "table": "holding-register",
                        "starting-address": 1,
                        "quantity": 6
                      }
                    ]
                  }
                ]
              }
            }
       * @endcode
       *
       * Only the first 3 elements are mandatory : @b mode, @b connection and @b settings,
       * the others are optional. In this example "modbuspp-server" is the key
       * to the JSON object that should be used. If the key provided is empty,
       * the file contains only one object corresponding to the configuration.
       *
       * For slave objects, only the @b id field is required.
       *
       * In blocks objects, the @b table and @b quantity members are the only mandatory.
       *
       * @param jsonfile JSON file path
       * @param key name of the object key in the JSON file corresponding to
       * the configuration to be applied
       */
      explicit Server (const std::string & jsonfile, const std::string & key = std::string());

      /**
       * @brief Default constructor
       *
       * object cannot be used without calling @b setBackend() or @b setConfig()
       */
      Server ();

      /**
       * @brief Destructor
       *
       * The destructor closes the connection if it is open and releases all
       * affected resources.
       */
      virtual ~Server();

      /**
       * @overload
       */
      virtual void close();

      /**
       * @brief Performs all server operations
       *
       * Wait at most @b timeoutMs ms for a request from a client and then
       * perform the necessary operations before responding.
       *
       * @return return the number of Modbus data of the response if successful.
       * Otherwise it shall return -1 and set errno: @b EMBBADCRC for a damaged
       * request, for example, or the error of the system if the link is lost. Without
       * setRecoveryLink(), it is also -1 when a TCP client leaves, and the server
       * still serves the others: setEventHandler() tells the difference.
       */
      int poll (long timeoutMs = 0);
      
      /**
       * @brief Start the server in a new thread
       * @return true if started
       */
      bool run();

      /**
       * @brief Shutdown the connection then stops the server if it is started in a thread
       */
      void terminate();

      /**
       * @brief Returns if the server is launched in a thread
       */
      bool isRunning() const;

      /**
       * @brief Adds a slave
       *
       * This function shall add a slave with the @b slaveAddr value.
       *
       * The behavior depends of network and the role of the device:
       * - @b RTU: Define the slave ID of the remote device to talk in master
       *  mode or set the internal slave ID in slave mode. According to the
       *  protocol, a Modbus device must only accept message holding its slave
       *  number or the special broadcast number.
       * - @b TCP: The slave number is only required in TCP if the message must
       *  reach a device on a serial link. Some not compliant devices or
       *  software (such as modpoll) uses the slave ID as unit identifier,
       *  that's incorrect (cf page 23 of Modbus Messaging Implementation
       *  Guide v1.0b) but without the slave value, the faulty remote device or
       *  software drops the requests !
       *
       *  The special value @b TcpSlave (255) can be used in TCP mode
       *  to restore the default value.
       * .
       *
       * @return the slave by reference
       * @sa slave()
       */
      BufferedSlave & addSlave (int slaveAddr, Device * master = 0);

      /**
       * @brief Returns the slave whose address is provided.
       *
       * The slave must have been added with @b addSlave() else a
       * std::out_of_range exception is thrown.
       *
       * The default value is the address 0 (broadcast) in RTU, 255 in TCP. The
       * constructor does not add these slaves: they must also have been added.
       */
      BufferedSlave & slave (int slaveAddr = -1);

      /**
       * @overload
       */
      const BufferedSlave & slave (int slaveAddr = -1) const;

      /**
       * @brief Returns a pointer to the slave whose address is provided.
       *
       * The slave must have been added with @b addSlave() else a
       * a nullptr is returned.
       *
       * The default value is the address 0 (broadcast) in RTU, 255 in TCP. The
       * constructor does not add these slaves: they must also have been added.
       */
      BufferedSlave * slavePtr (int slaveAddr = -1);

      /**
       * @overload
       */
      const BufferedSlave * slavePtr (int slaveAddr = -1) const;

      /**
       * @brief Slave table access operator
       *
       * server being an object of class Server, @b server[i] is equivalent to
       * @b server.slave(i)
       */
      BufferedSlave &operator[] (int);

      /**
       * @overload
       */
      const BufferedSlave &operator[] (int) const;

      /**
       * @brief Check if the slave at the given address @b slaveAddr exists
       */
      bool hasSlave (int slaveAddr) const;

      /**
       * @brief Returns the list of slaves as a map indexed by identifier number 
       */
      const std::map <int, std::shared_ptr<BufferedSlave>> & slaves() const;
      
      /**
       * @brief Set the message callback function @b cb
       * 
       * Used to intercept received messages. The function thus installed will 
       * be called if the slave address (unit identifier) does not correspond to 
       * any slave registered by Server::addSlave().This will make it possible 
       * to process MODBUS messages not supported by libmodbus or, to route the 
       * messages to links not supported by libmodbus.  
       *
       * The content of the message is not checked: it is the one sent by the client.
       * For example, quantity() may be 65535. Check it before you use it.
       *
       * In a server started by run(), the callbacks are called by its thread. If a
       * callback throws an exception, it is written on std::cerr and the server goes
       * on. With poll(), the exception is for the program that called poll().
       * A callback may call terminate() or close(): the server stops after it.
       */
      void setMessageCallback (Message::Callback cb);

      /**
       * @brief Return the message callback function
       */
      Message::Callback messageCallback() const;

      /**
       * @brief Sets the maximum number of TCP clients connected at the same time
       *
       * The clients are served in turn, one request at a time: the next request is
       * only read when the current one has its response. With a Router, there is
       * therefore only one exchange at a time with the slaves, and the clients wait
       * if a slave does not answer.
       *
       * When a client connects while @b max clients are already connected, it takes
       * the place of the one that has been silent for the longest time.
       *
       * It has no effect with the Rtu backend.
       *
       * @param max from 1 to 60, 8 by default. An exception std::invalid_argument
       * is thrown for another value, std::logic_error if the server is open.
       */
      void setMaxClients (int max);

      /**
       * @brief Return the maximum number of TCP clients
       */
      int maxClients() const;

      /**
       * @brief Sets the function that receives the events of the links
       *
       * For example to write them in a log: clients that come and leave, links lost
       * and restored.
       *
       * It is called by the thread that calls poll(), or by the thread of the server
       * after run(). It must not close nor destroy the server. Its exceptions are
       * ignored.
       *
       * @param handler the function, or @b nullptr to remove it. An exception
       * std::logic_error is thrown if the server is open.
       */
      void setEventHandler (ServerEventHandler handler);

    protected:
      class Private;
      Server (Private &dd);

    private:
      PIMP_DECLARE_PRIVATE (Server)
  };
}

/* ========================================================================== */
