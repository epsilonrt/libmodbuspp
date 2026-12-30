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
#include "bufferedslave_p.h"
#include "bits_p.h"
#include "config.h"
#include <algorithm>
#include <memory>

namespace Modbus {

  // ---------------------------------------------------------------------------
  // Returns true if nb elements from start are all in the block.
  // When they are not, the device is not asked, and modbus_reply() answers with
  // the right exception.
  static bool isInBlock (int start, int nb, int blockStart, int blockSize) {

    return nb >= 1 && start >= blockStart && start + nb <= blockStart + blockSize;
  }

  // ---------------------------------------------------------------------------
  //
  //                         BufferedSlave Class
  //
  // ---------------------------------------------------------------------------

  // ---------------------------------------------------------------------------
  BufferedSlave::BufferedSlave (BufferedSlave::Private &dd) : Slave (dd) {}

  // ---------------------------------------------------------------------------
  BufferedSlave::BufferedSlave () : Slave (*new Private (this)) {}

  // ---------------------------------------------------------------------------
  BufferedSlave::BufferedSlave (int s, Device * d) :
    Slave (*new Private (this, s, d)) {}

  // ---------------------------------------------------------------------------
  BufferedSlave::~BufferedSlave() = default;

  // ---------------------------------------------------------------------------
  bool BufferedSlave::isValid() const {

    return (number() >= 0);
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::setBlock (Table t, int nmemb, int startAddr) {
    PIMP_D (BufferedSlave);

    if (nmemb < 0 || nmemb > 65536) {

      errno = EINVAL;
      return -1;
    }
    if (startAddr < 0) {

      startAddr = d->pduAddressing ? 0 : 1;
    }

    switch (t) {
      case DiscreteInput:
        return d->setDiscreteInputBlock (startAddr, nmemb);
      case Coil:
        return d->setCoilBlock (startAddr, nmemb);
      case InputRegister:
        return d->setInputRegisterBlock (startAddr, nmemb);
      case HoldingRegister:
        return d->setHoldingRegisterBlock (startAddr, nmemb);
    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  void BufferedSlave::setBeforeReplyCallback (Message::Callback cb) {
    PIMP_D (BufferedSlave);
    d->beforeReplyCB = cb;
  }

  // ---------------------------------------------------------------------------
  Message::Callback BufferedSlave::beforeReplyCallback() const {
    PIMP_D (const BufferedSlave);
    return d->beforeReplyCB;
  }

  // ---------------------------------------------------------------------------
  Message::Callback BufferedSlave::afterReplyCallback() const {
    PIMP_D (const BufferedSlave);
    return d->afterReplyCB;
  }

  // ---------------------------------------------------------------------------
  void BufferedSlave::setAfterReplyCallback (Message::Callback cb) {
    PIMP_D (BufferedSlave);
    d->afterReplyCB = cb;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::readFromDevice (const Request * req) {

    if (req) {
      PIMP_D (BufferedSlave);

      if (isOpen()) {
        int offset;
        int start = req->startingAddress();
        int nb = req->quantity();

        switch (req->function()) {

          case ReadCoils: {
            if (!isInBlock (start, nb, d->map->start_bits, d->map->nb_bits)) {

              return 0;
            }
            offset = start - d->map->start_bits;
            std::unique_ptr<bool[]> dest (new bool[nb]);
            const int rc = Slave::readCoils (start + (pduAddressing() ? 0 : 1), dest.get(), nb);

            boolsToBits (&d->map->tab_bits[offset], dest.get(), rc);
            return rc;
          }
          break;

          case ReadDiscreteInputs: {
            if (!isInBlock (start, nb, d->map->start_input_bits, d->map->nb_input_bits)) {

              return 0;
            }
            offset = start - d->map->start_input_bits;
            std::unique_ptr<bool[]> dest (new bool[nb]);
            const int rc = Slave::readDiscreteInputs (start + (pduAddressing() ? 0 : 1), dest.get(), nb);

            boolsToBits (&d->map->tab_input_bits[offset], dest.get(), rc);
            return rc;
          }
          break;

          case ReadHoldingRegisters: {
            if (!isInBlock (start, nb, d->map->start_registers, d->map->nb_registers)) {

              return 0;
            }
            offset = start - d->map->start_registers;
            uint16_t * dest = &d->map->tab_registers[offset];

            return Slave::readRegisters (start + (pduAddressing() ? 0 : 1), dest, nb);
          }
          break;

          case ReadInputRegisters: {
            if (!isInBlock (start, nb, d->map->start_input_registers, d->map->nb_input_registers)) {

              return 0;
            }
            offset = start - d->map->start_input_registers;
            uint16_t * dest = &d->map->tab_input_registers[offset];

            return Slave::readInputRegisters (start + (pduAddressing() ? 0 : 1), dest, nb);
          }
          break;

          case ReportServerId: {
            d->idReport.resize (MaxPduLength, 0);

            nb = Slave::reportSlaveId (d->idReport.size(), d->idReport.data());
            d->idReport.resize (std::max (nb, 0));
            return nb;
          }
          break;

          case ReadWriteMultipleRegisters:
            // TODO
            break;

          default:
            break;
        }
      }
      return 0;
    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::readFromDevice (const Request & req) {

    return readFromDevice (&req);
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::writeToDevice (const Request * req) {

    if (req) {
      PIMP_D (BufferedSlave);

      if (isOpen()) {
        int offset;
        int start = req->startingAddress();
        int nb = req->quantity();

        switch (req->function()) {

          case WriteSingleCoil: {
            if (!isInBlock (start, 1, d->map->start_bits, d->map->nb_bits)) {

              return 0;
            }
            offset = start - d->map->start_bits;

            return Slave::writeCoil (start + (pduAddressing() ? 0 : 1), d->map->tab_bits[offset] != 0);
          }
          break;

          case WriteMultipleCoils: {
            if (!isInBlock (start, nb, d->map->start_bits, d->map->nb_bits)) {

              return 0;
            }
            offset = start - d->map->start_bits;
            std::unique_ptr<bool[]> src (new bool[nb]);

            bitsToBools (src.get(), &d->map->tab_bits[offset], nb);
            return Slave::writeCoils (start + (pduAddressing() ? 0 : 1), src.get(), nb);
          }
          break;

          case WriteSingleRegister: {
            if (!isInBlock (start, 1, d->map->start_registers, d->map->nb_registers)) {

              return 0;
            }
            offset = start - d->map->start_registers;

            return Slave::writeRegister (start + (pduAddressing() ? 0 : 1), d->map->tab_registers[offset]);
          }
          break;

          case WriteMultipleRegisters: {
            if (!isInBlock (start, nb, d->map->start_registers, d->map->nb_registers)) {

              return 0;
            }
            offset = start - d->map->start_registers;
            uint16_t * src = &d->map->tab_registers[offset];

            return Slave::writeRegisters (start + (pduAddressing() ? 0 : 1), src, nb);
          }
          break;

          case ReadWriteMultipleRegisters:
            // TODO
            break;

          default:
            break;
        }
      }
      return 0;
    }
    errno = EINVAL;
    return -1;
  }


  // ---------------------------------------------------------------------------
  // overload
  int BufferedSlave::readCoils (int addr, bool * dest, int nb) {
    PIMP_D (BufferedSlave);

    int pduAddr = pduAddress (addr);

    if ( (pduAddr >= d->map->start_bits) &&
         (pduAddr < (d->map->start_bits + d->map->nb_bits))) {
      int offset = pduAddr - d->map->start_bits;
      uint8_t * src = &d->map->tab_bits[offset];

      nb = std::min (nb, (d->map->nb_bits - offset));

      if (isOpen()) {
        int rc = Slave::readCoils (addr, dest, nb);
        if (rc < 0) {

          return rc;
        }
        boolsToBits (src, dest, nb);
      }
      bitsToBools (dest, src, nb);
      return nb;
    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  // overload
  int BufferedSlave::readDiscreteInputs (int addr, bool * dest, int nb) {
    PIMP_D (BufferedSlave);

    int pduAddr = pduAddress (addr);

    if ( (pduAddr >= d->map->start_input_bits) &&
         (pduAddr < (d->map->start_input_bits + d->map->nb_input_bits))) {
      int offset = pduAddr - d->map->start_input_bits;
      uint8_t * src = &d->map->tab_input_bits[offset];

      nb = std::min (nb, (d->map->nb_input_bits - offset));

      if (isOpen()) {
        int rc = Slave::readDiscreteInputs (addr, dest, nb);
        if (rc < 0) {

          return rc;
        }
        boolsToBits (src, dest, nb);
      }
      bitsToBools (dest, src, nb);
      return nb;

    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  // overload
  int BufferedSlave::readRegisters (int addr, uint16_t * dest, int nb) {
    PIMP_D (BufferedSlave);

    int pduAddr = pduAddress (addr);

    if ( (pduAddr >= d->map->start_registers) &&
         (pduAddr < (d->map->start_registers + d->map->nb_registers))) {
      int offset = pduAddr - d->map->start_registers;
      uint16_t * src = &d->map->tab_registers[offset];

      nb = std::min (nb, (d->map->nb_registers - offset));

      if (isOpen()) {
        int rc = Slave::readRegisters (addr, src, nb);
        if (rc < 0) {

          return rc;
        }
      }
      memcpy (dest, src, nb * sizeof (dest[0]));
      return nb;
    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  // overload
  int BufferedSlave::readInputRegisters (int addr, uint16_t * dest, int nb) {
    PIMP_D (BufferedSlave);

    int pduAddr = pduAddress (addr);

    if ( (pduAddr >= d->map->start_input_registers) &&
         (pduAddr < (d->map->start_input_registers + d->map->nb_input_registers))) {
      int offset = pduAddr - d->map->start_input_registers;
      uint16_t * src = &d->map->tab_input_registers[offset];

      nb = std::min (nb, (d->map->nb_input_registers - offset));

      if (isOpen()) {
        int rc = Slave::readInputRegisters (addr, src, nb);
        if (rc < 0) {

          return rc;
        }
      }

      memcpy (dest, src, nb * sizeof (dest[0]));
      return nb;
    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  // overload
  int BufferedSlave::writeCoils (int addr, const bool * src, int nb) {
    PIMP_D (BufferedSlave);

    int pduAddr = pduAddress (addr);

    if ( (pduAddr >= d->map->start_bits) &&
         (pduAddr < (d->map->start_bits + d->map->nb_bits)))  {
      int offset = pduAddr - d->map->start_bits;
      uint8_t * dest = &d->map->tab_bits[offset];

      nb = std::min (nb, (d->map->nb_bits - offset));

      boolsToBits (dest, src, nb);
      if (isOpen()) {

        if (nb == 1) {

          return Slave::writeCoil (addr, src[0]);
        }
        else {

          return  Slave::writeCoils (addr, src, nb);
        }
      }

      return nb;
    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  // overload
  int BufferedSlave::writeCoil (int addr, bool value) {

    return writeCoils (addr, &value, 1);
  }

  // ---------------------------------------------------------------------------
  // overload
  int BufferedSlave::writeRegisters (int addr, const uint16_t * src, int nb) {
    PIMP_D (BufferedSlave);

    int pduAddr = pduAddress (addr);

    if ( (pduAddr >= d->map->start_registers) &&
         (pduAddr < (d->map->start_registers + d->map->nb_registers)))  {
      int offset = pduAddr - d->map->start_registers;
      uint16_t * dest = &d->map->tab_registers[offset];

      nb = std::min (nb, (d->map->nb_registers - offset));

      memcpy (dest, src, nb * sizeof (dest[0]));
      if (isOpen()) {
        if (nb == 1) {

          return Slave::writeRegister (addr, dest[0]);
        }
        else {

          return  Slave::writeRegisters (addr, dest, nb);
        }
      }
      return nb;
    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  // overload
  int BufferedSlave::writeRegister (int addr, uint16_t value) {

    return writeRegisters (addr, &value, 1);
  }

  // ---------------------------------------------------------------------------
  // overload
  int BufferedSlave::writeReadRegisters (int write_addr, const uint16_t * write_src, int write_nb,
                                         int read_addr, uint16_t * read_dest, int read_nb) {
    PIMP_D (BufferedSlave);

    int pduReadAddr = pduAddress (read_addr);
    int pduWriteAddr = pduAddress (write_addr);

    if ( (pduReadAddr >= d->map->start_registers) &&
         (pduWriteAddr >= d->map->start_registers) &&
         (pduReadAddr < (d->map->start_registers + d->map->nb_registers)) &&
         (pduWriteAddr < (d->map->start_registers + d->map->nb_registers)))  {
      int offsetRead = pduReadAddr - d->map->start_registers;
      int offsetWrite = pduWriteAddr - d->map->start_registers;
      uint16_t * destRead = &d->map->tab_registers[offsetRead];
      uint16_t * srcWrite = &d->map->tab_registers[offsetWrite];

      read_nb = std::min (read_nb, (d->map->nb_registers - offsetRead));
      write_nb = std::min (write_nb, (d->map->nb_registers - offsetWrite));

      memcpy (srcWrite, write_src, write_nb * sizeof (srcWrite[0]));
      if (isOpen()) {

        read_nb =  Slave::writeReadRegisters (write_addr, srcWrite, write_nb,
                                              read_addr, destRead, read_nb);
      }

      if (read_nb >= 0) {

        memcpy (read_dest, destRead, read_nb * sizeof (srcWrite[0]));
      }
      return read_nb;

    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  // overload
  int BufferedSlave::reportSlaveId (uint16_t max_dest, uint8_t * dest) {
    PIMP_D (BufferedSlave);

    if (isOpen()) {

      d->idReport.resize (MaxPduLength, 0);

      int rc = Slave::reportSlaveId (d->idReport.size(), d->idReport.data());
      if (rc < 0) {

        return rc;
      }
      d->idReport.resize (rc);
    }
    max_dest = std::min (max_dest, static_cast<uint16_t> (d->idReport.size()));
    memcpy (dest, d->idReport.data(), max_dest);
    return max_dest;
  }

// ---------------------------------------------------------------------------
  int BufferedSlave::writeDiscreteInputs (int addr, const bool * src, int nb) {
    PIMP_D (BufferedSlave);

    addr = pduAddress (addr);

    if ( (addr >= d->map->start_input_bits) &&
         (addr < (d->map->start_input_bits + d->map->nb_input_bits)))  {
      int offset = addr - d->map->start_input_bits;
      uint8_t * dest = &d->map->tab_input_bits[offset];

      nb = std::min (nb, (d->map->nb_input_bits - offset));
      boolsToBits (dest, src, nb);
      return nb;
    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::writeDiscreteInput (int addr, bool value) {

    return writeDiscreteInputs (addr, &value, 1);
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::writeInputRegisters (int addr, const uint16_t * src, int nb) {
    PIMP_D (BufferedSlave);

    addr = pduAddress (addr);

    if ( (addr >= d->map->start_input_registers) &&
         (addr < (d->map->start_input_registers + d->map->nb_input_registers)))  {
      int offset = addr - d->map->start_input_registers;
      uint16_t * dest = &d->map->tab_input_registers[offset];

      nb = std::min (nb, (d->map->nb_input_registers - offset));
      memcpy (dest, src, nb * sizeof (dest[0]));
      return nb;
    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::writeInputRegister (int addr, uint16_t value) {

    return writeInputRegisters (addr, &value, 1);
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::updateSlaveFromBlock (Table t) {
    PIMP_D (BufferedSlave);

    switch (t) {
      case Coil:
        return d->updateSlaveCoilFromBlock();
      case HoldingRegister:
        return d->updateSlaveHoldingRegisterFromBlock();
    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  bool BufferedSlave::updateSlaveFromBlock () {

    return updateSlaveFromBlock (Coil) >= 0 &&
           updateSlaveFromBlock (HoldingRegister) >= 0;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::updateBlockFromSlave (Table t) {
    PIMP_D (BufferedSlave);

    switch (t) {
      case DiscreteInput:
        return d->updateDiscreteInputBlockFromSlave();
      case Coil:
        return d->updateCoilBlockFromSlave();
      case InputRegister:
        return d->updateInputRegisterBlockFromSlave();
      case HoldingRegister:
        return d->updateHoldingRegisterBlockFromSlave();
    }
    errno = EINVAL;
    return -1;
  }

  // ---------------------------------------------------------------------------
  bool BufferedSlave::updateBlockFromSlave () {

    return updateBlockFromSlave (Coil) >= 0 &&
           updateBlockFromSlave (HoldingRegister) >= 0 &&
           updateBlockFromSlave (DiscreteInput) >= 0 &&
           updateBlockFromSlave (InputRegister) >= 0;
  }

  // ---------------------------------------------------------------------------
  // protected
  modbus_mapping_t * BufferedSlave::map() {
    PIMP_D (BufferedSlave);

    return d->map;
  }

  // ---------------------------------------------------------------------------
  // protected
  const modbus_mapping_t * BufferedSlave::map() const {
    PIMP_D (const BufferedSlave);

    return d->map;
  }

  // ---------------------------------------------------------------------------
  //
  //                         BufferedSlave::Private Class
  //
  // ---------------------------------------------------------------------------

  // ---------------------------------------------------------------------------
  BufferedSlave::Private::Private (BufferedSlave * q) :
    Slave::Private (q), map (modbus_mapping_new (0, 0, 0, 0)),
    beforeReplyCB (0), afterReplyCB (0) {

  }

  // ---------------------------------------------------------------------------
  BufferedSlave::Private::Private (BufferedSlave * q, int s, Device * d) :
    Private (q) {

    id = s;
    dev = d;
  }

  // ---------------------------------------------------------------------------
  BufferedSlave::Private::~Private() {

    modbus_mapping_free (map);
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::Private::updateDiscreteInputBlockFromSlave() {
    PIMP_Q (Slave);

    int nb = map->nb_input_bits;
    if (q->isOpen() && nb > 0) {
      int addr = q->dataAddress (map->start_input_bits);
      std::unique_ptr<bool[]> dest (new bool[nb]);
      const int rc = q->readDiscreteInputs (addr, dest.get(), nb);

      boolsToBits (map->tab_input_bits, dest.get(), rc);
      return rc;
    }
    return 0;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::Private::updateCoilBlockFromSlave() {
    PIMP_Q (Slave);

    int nb = map->nb_bits;
    if (q->isOpen() && nb > 0) {
      int addr = q->dataAddress (map->start_bits);
      std::unique_ptr<bool[]> dest (new bool[nb]);
      const int rc = q->readCoils (addr, dest.get(), nb);

      boolsToBits (map->tab_bits, dest.get(), rc);
      return rc;
    }
    return 0;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::Private::updateHoldingRegisterBlockFromSlave() {
    PIMP_Q (Slave);

    int nb = map->nb_registers;
    if (q->isOpen() && nb > 0) {
      int addr = q->dataAddress (map->start_registers);
      uint16_t * dest = map->tab_registers;

      return  q->readRegisters (addr, dest, nb);
    }
    return 0;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::Private::updateInputRegisterBlockFromSlave() {
    PIMP_Q (Slave);

    int nb = map->nb_input_registers;
    if (q->isOpen() && nb > 0) {
      int addr = q->dataAddress (map->start_input_registers);
      uint16_t * dest = map->tab_input_registers;

      return  q->readInputRegisters (addr, dest, nb);
    }
    return 0;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::Private::updateSlaveCoilFromBlock() {
    PIMP_Q (Slave);

    int nb = map->nb_bits;
    if (q->isOpen() && nb > 0) {
      int addr = q->dataAddress (map->start_bits);
      uint8_t * src = map->tab_bits;

      if (nb == 1) {

        return q->writeCoil (addr, src[0] != 0);
      }
      else {

        std::unique_ptr<bool[]> values (new bool[nb]);

        bitsToBools (values.get(), src, nb);
        return  q->writeCoils (addr, values.get(), nb);
      }
    }
    return 0;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::Private::updateSlaveHoldingRegisterFromBlock() {
    PIMP_Q (Slave);

    int nb = map->nb_registers;
    if (q->isOpen() && nb > 0) {
      int addr = q->dataAddress (map->start_registers);
      uint16_t * src = map->tab_registers;

      if (nb == 1) {

        return q->writeRegister (addr, src[0]);
      }
      else {

        return  q->writeRegisters (addr, src, nb);
      }
    }
    return 0;
  }

  // ---------------------------------------------------------------------------
  // Changes the size of a block: its values are kept, and the new ones are 0
  template <typename T>
  static bool resizeBlock (T *& tab, int & nb, int nmemb) {

    if (nmemb == 0) {

      free (tab);
      tab = NULL;
    }
    else if (! tab || nmemb != nb) {
      T * ptr = static_cast<T *> (realloc (tab, nmemb * sizeof (T)));

      if (! ptr) {

        return false; // ENOMEM, the block is unchanged
      }
      const int kept = tab ? nb : 0;
      if (nmemb > kept) {

        memset (&ptr[kept], 0, (nmemb - kept) * sizeof (T));
      }
      tab = ptr;
    }
    nb = nmemb;
    return true;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::Private::setCoilBlock (int addr, int nmemb) {
    PIMP_Q (BufferedSlave);

    if (! resizeBlock (map->tab_bits, map->nb_bits, nmemb)) {

      return -1;
    }
    map->start_bits = q->pduAddress (addr);
    return nmemb;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::Private::setDiscreteInputBlock (int addr, int nmemb) {
    PIMP_Q (BufferedSlave);

    if (! resizeBlock (map->tab_input_bits, map->nb_input_bits, nmemb)) {

      return -1;
    }
    map->start_input_bits = q->pduAddress (addr);
    return nmemb;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::Private::setHoldingRegisterBlock (int addr, int nmemb) {
    PIMP_Q (BufferedSlave);

    if (! resizeBlock (map->tab_registers, map->nb_registers, nmemb)) {

      return -1;
    }
    map->start_registers = q->pduAddress (addr);
    return nmemb;
  }

  // ---------------------------------------------------------------------------
  int BufferedSlave::Private::setInputRegisterBlock (int addr, int nmemb) {
    PIMP_Q (BufferedSlave);

    if (! resizeBlock (map->tab_input_registers, map->nb_input_registers, nmemb)) {

      return -1;
    }
    map->start_input_registers = q->pduAddress (addr);
    return nmemb;
  }

  // ---------------------------------------------------------------------------
  //
  //                         Modbus::Json Namespace
  //
  // ---------------------------------------------------------------------------
  namespace Json {

    // -------------------------------------------------------------------------
    void setConfig (BufferedSlave * s, const nlohmann::json & j) {

      setConfig (reinterpret_cast<Slave *> (s), j);
      forEach (j, "blocks", [s] (const nlohmann::json & block) {
        int startAddr = s->dataAddress (0);
        DataType dt (Uint16);
        const auto table = get<Table> (block, "table");
        const auto quantity = get<int> (block, "quantity");
        const bool isRegister = (table == InputRegister || table == HoldingRegister);
        int size = 1; // registers of an element

        if (get (block, "starting-address", startAddr) && (startAddr < 0 || startAddr > 65536)) {

          throw std::invalid_argument ("invalid value " + std::to_string (startAddr) +
                                       " for \"starting-address\"");
        }
        if (get (block, "data-type", dt.value()) && isRegister) {

          size = static_cast<int> (dt.size() / sizeof (uint16_t));
        }

        if (quantity < 0 || quantity > 65536 / size ||
            s->setBlock (table, quantity * size, startAddr) < 0) {

          throw std::invalid_argument ("invalid value " + std::to_string (quantity) +
                                       " for \"quantity\"");
        }

        // By default, the values are those of the beginning of the block
        int addr = startAddr;
        get (block, "values-address", addr);
        if (isRegister) {

          writeRegisters (s, block, addr);
        }
        else {

          // Coils and discrete inputs
          writeBits (s, block, addr, quantity - (addr - startAddr));
        }
      });
    }

    //--------------------------------------------------------------------------
    void writeBits (BufferedSlave * s, const nlohmann::json & block, int addr, int nmemb) {
      const auto it = block.find ("values");

      if (it != block.end()) {
        const auto table = get<Table> (block, "table");
        std::vector<uint8_t> bits;

        getBitValues (bits, nmemb, *it);
        if (! bits.empty()) {
          const int nb = static_cast<int> (bits.size());
          std::unique_ptr<bool[]> src (new bool[nb]);

          bitsToBools (src.get(), bits.data(), nb);
          if ( (table == Coil ? s->writeCoils (addr, src.get(), nb) :
                s->writeDiscreteInputs (addr, src.get(), nb)) != nb) {

            throw std::invalid_argument ("the block is too small for its \"values\"");
          }
        }
      }
    }

    //--------------------------------------------------------------------------
    void writeRegisters (BufferedSlave * s, const nlohmann::json & block, int addr) {
      DataType dt (Uint16);

      get (block, "data-type", dt.value());
      switch (dt.value()) {
        case Uint16:
          writeRegisters<uint16_t> (s, block, addr);
          break;
        case Uint32:
          writeRegisters<uint32_t> (s, block, addr);
          break;
        case Uint64:
          writeRegisters<uint64_t> (s, block, addr);
          break;
        case Int16:
          writeRegisters<int16_t> (s, block, addr);
          break;
        case Int32:
          writeRegisters<int32_t> (s, block, addr);
          break;
        case Int64:
          writeRegisters<int64_t> (s, block, addr);
          break;
        case Float:
          writeRegisters<float> (s, block, addr);
          break;
        case Double:
          writeRegisters<double> (s, block, addr);
          break;
        case LongDouble:
          writeRegisters<long double> (s, block, addr);
          break;
      }
    }

    //--------------------------------------------------------------------------
    // A number or a boolean is a bit, a string is a byte: 8 bits, the least
    // significant first. The bits of the last byte beyond nmemb are ignored.
    void getBitValues (std::vector<uint8_t> & data, int nmemb,
                       const nlohmann::json & values) {

      if (! values.is_array()) {

        throw std::invalid_argument ("\"values\" must be an array");
      }
      for (const auto & v : values) {

        if (static_cast<int> (data.size()) >= nmemb) {

          throw std::invalid_argument ("the block is too small for its \"values\"");
        }
        if (v.is_string()) {
          uint16_t byte = dataValue<uint16_t> (v);

          if (byte > 0xFF) {

            throw std::invalid_argument ("invalid value " + v.dump() +
                                         ", a byte is between 0 and 0xFF");
          }
          for (int i = 0; i < 8 && static_cast<int> (data.size()) < nmemb; i++) {

            data.push_back ( (byte >> i) & 1);
          }
        }
        else {
          int i = dataValue<int> (v);

          if (i != 0 && i != 1) {

            throw std::invalid_argument ("invalid value " + v.dump() +
                                         ", a bit is 0, 1, true or false");
          }
          data.push_back (static_cast<uint8_t> (i));
        }
      }
    }
  }
}
/* ========================================================================== */
