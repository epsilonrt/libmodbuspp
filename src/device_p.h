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

#include <fstream>
#include <exception>
#include <istream>
#include <string>
#include <vector>
#include <modbuspp/device.h>
#include <modbuspp/netlayer.h>
#include "json_p.h"

namespace Modbus {

  class Device::Private {

    public:
      Private (Device * q);
      virtual ~Private();
      virtual void setBackend (Net net, const std::string & connection,
                               const std::string & settings);
      virtual void setConfig (const nlohmann::json & config);

      virtual void checkConfig (const nlohmann::json & config,
                                std::vector<std::string> & warnings) const;

      void setConfigFromFile (const std::string & jsonfile,
                              const std::string & key);
      void setConfigFromStream (std::istream & is, const std::string & name,
                                const std::string & key);

      virtual bool open();
      virtual void close();
      void closeRtsGpio();
      inline modbus_t * ctx() {
        return backend->context();
      }
      inline modbus_t * ctx() const {
        return backend->context();
      }
      int defaultSlave (int addr) const;
      virtual bool isConnected () const;
      static std::string linkName (const NetLayer & link); // the port, or host:service
      void printError (const char * what = nullptr) const;

      Device * const q_ptr;
      bool isOpen;
      std::string openError; // reason of the last failure of open()
      NetLayer * backend;
      bool recoveryLink;
      bool debug;

      PIMP_DECLARE_PUBLIC (Device)
  };
}

/* ========================================================================== */
