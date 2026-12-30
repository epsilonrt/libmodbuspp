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

#include <modbuspp/slave.h>
#include <modbuspp/request.h>
#include <modbuspp/response.h>

namespace Modbus {

  class Request;

  /**
    * @class BufferedSlave
    * @brief Buffered Slave
    *
    * @author Pascal JEAN, aka epsilonrt
    * @copyright GNU Lesser General Public License
    */
  class BufferedSlave : public Slave {

    public:

      friend class Server;

      /**
       * @brief Constructor
       *
       * Constructor of a new buffered slave with the slaveAddr identifier.
       * If the device @b dev is provided, usually of the class @b Master and
       * @b dev->isOpen() returns true:
       * - The requested data is actually read, then stored in the memory
       * buffer before being returned.
       * - The data provided is actually written, after being stored in
       * the memory buffer.
       */
      BufferedSlave (int slaveAddr, Device * dev = 0);

      /**
       * @brief Default Constructor
       *
       * object cannot be used without calling setNumber()
       */
      BufferedSlave ();

      /**
       * @brief Destructor
       */
      virtual ~BufferedSlave();

      /**
       * @brief returns true if number() is sets
       */
      bool isValid() const;

      /**
       * @brief Setting a block of data in the memory map.
       *
       * A single block of type @b t can be defined for a given slave.
       * The block has @b nmemb elements, up to 65536, and starts at @b startAddr.
       * If this block already exists, its size changes: its values are kept, and the
       * new ones are 0.
       *
       * @warning Nothing protects a block that the program changes while the server
       * uses it in its thread, see Server::run(). A value of several registers may be
       * read by a client when only a part of it has been written. With Server::poll(),
       * change the blocks between two calls.
       * @return number of elements actually allocated, -1 if error
       */
      int setBlock (Table t, int nmemb, int startAddr = -1);

      /**
       * @brief Set the before reply callback function @b cb of this slave
       *
       * This function is called before the main message manager responds to the
       * master by sending it a response from the contents of the memory map, or
       * the response of the device if this slave is routed.
       *
       * If it does not return 0, the server does not answer. If it throws an
       * exception, the client receives the exception 4 (server device failure).
       *
       * The request is not checked yet, see Server::setMessageCallback().
       */
      void setBeforeReplyCallback (Message::Callback cb);

      /**
       * @brief Set the after reply callback function @b cb of this slave
       *
       * This function is called after the main message manager responds to the
       * master by sending it a response from the contents of the memory map, or
       * the response of the device if this slave is routed.
       */
      void setAfterReplyCallback (Message::Callback cb);

      /**
       * @brief Return the before reply callback function @b cb of this slave
       */
      Message::Callback beforeReplyCallback() const;

      /**
       * @brief Return the after reply callback function @b cb of this slave
       */
      Message::Callback afterReplyCallback() const;

      /**
       * @overload
       */
      virtual int readDiscreteInputs (int addr, bool * dest, int nb = 1);

      /**
       * @overload
       */
      virtual int readCoils (int addr, bool * dest, int nb = 1);

      /**
       * @overload
       */
      virtual int writeCoil (int addr, bool src);

      /**
       * @overload
       */
      virtual int writeCoils (int addr, const bool * src, int nb);

      /**
       * @overload
       */
      virtual int readInputRegisters (int addr, uint16_t * dest, int nb = 1);

      /**
       * @overload
       */
      virtual int readRegisters (int addr, uint16_t * dest, int nb = 1);

      /**
       * @overload
       */
      virtual int writeRegister (int addr, uint16_t value);

      /**
       * @overload
       */
      virtual int writeRegisters (int addr, const uint16_t * src, int nb);

      /**
       * @overload
       */
      virtual int writeReadRegisters (int write_addr, const uint16_t * src, int write_nb,
                                      int  read_addr, uint16_t * dest, int read_nb);

      /**
       * @overload
       */
      virtual int reportSlaveId (uint16_t max_dest, uint8_t * dest);

      /**
       * @brief Write a single discrete input (bit)
       *
       * This function shall write the status of @b src at the address @b addr of
       * the memory map.
       *
       * @return 1 if successful.
       * Otherwise it shall return -1 and set errno.
       */
      int writeDiscreteInput (int addr, bool src);

      /**
       * @brief Read many discrete inputs (bits)
       *
       * This function shall read the status of the @b nb bits (input) to the
       * address @b addr of the memory map. The result of reading is stored
       * in @b dest array as boolean.
       *
       * @return the number of read bits if successful.
       * Otherwise it shall return -1 and set errno.
       */
      int writeDiscreteInputs (int addr, const bool * src, int nb);


      /**
       * @brief Write a single register
       *
       * This function shall write the value of @b value input register at
       * the address @b addr of the memory map.
       *
       * @return 1 if successful.
       * Otherwise it shall return -1 and set errno.
       */
      int writeInputRegister (int addr, uint16_t value);

      /**
       * @brief Write many input registers
       *
       * This function shall write the content of the @b nb input registers
       * from the array @b src at address @b addr of the memory map.
       *
       * @return number of written registers if successful.
       * Otherwise it shall return -1 and set errno.
       */
      int writeInputRegisters (int addr, const uint16_t * src, int nb);

      /**
       * @brief Write many input data
       *
       * Data is a template class for storing, transmitting, and receiving
       * arithmetic data in multiple 16-bit Modbus registers.
       *
       * This function shall write the content of the @b nb input data
       * from the array @b src at address @b addr of the memory map.
       *
       * @return number of written input Modbus registers (16-bit) if successful.
       * Otherwise it shall return -1.
       */
      template <typename T, Endian e> int writeInputRegisters (int addr, Data<T, e> * src, int nb = 1) {
        std::vector<uint16_t> buf;

        for (int i = 0; i < nb; i++) {

          src[i].updateRegisters();
          for (auto & r : src[i].registers()) {
            buf.push_back (r);
          }
        }
        return writeInputRegisters (addr, buf.data(), buf.size());;
      }

      /**
       * @brief Write a single input data
       *
       * Data is a template class for storing, transmitting, and receiving
       * arithmetic data in multiple 16-bit Modbus registers.
       *
       * This function shall write a single input data
       * from @b value at address @b addr of the device.
       *
       * @return number of written input Modbus registers (16-bit) if successful.
       * Otherwise it shall return -1.
       */
      template <typename T, Endian e> int writeInputRegister (int addr, Data<T, e> & value) {

        value.updateRegisters();
        return writeInputRegisters (addr, value.registers().data(), value.registers().size());
      }
      
      /**
       * @brief Update the real slave from data block  @b t
       * 
       * @warning Only coils and holding registers may be update from data blocks.
       * 
       * @return number of written Modbus items if successful.
       * Otherwise it shall return -1 and set errno.
       */
      int updateSlaveFromBlock (Table t);

      /**
       * @brief Update the real slave from coils and holding registers data blocks
       * 
       * @return true successful.
       * Otherwise it shall return false and set errno.
       */
      bool updateSlaveFromBlock ();
      
      /**
       * @brief Update data block  @b t from the real slave
       * 
       * @return the number of read items if successful.
       * Otherwise it shall return -1 and set errno.
       */
      int updateBlockFromSlave (Table t);

      /**
       * @brief Update all data blocks from the real slave 
       * 
       * @return true successful.
       * Otherwise it shall return false and set errno.
       */
      bool updateBlockFromSlave ();

      using Slave::readInputRegisters;
      using Slave::readInputRegister;
      using Slave::readRegister;
      using Slave::readRegisters;
      using Slave::writeRegisters;
      using Slave::writeRegister;
      using Slave::reportSlaveId;

    protected:
      class Private;
      BufferedSlave (Private &dd);
      modbus_mapping_t * map();
      const modbus_mapping_t * map() const;
      int readFromDevice (const Request * req);
      int readFromDevice (const Request & req);
      int writeToDevice (const Request * req);
      int writeToDevice (const Request & req);

    private:
      PIMP_DECLARE_PRIVATE (BufferedSlave)
  };
}

/* ========================================================================== */
