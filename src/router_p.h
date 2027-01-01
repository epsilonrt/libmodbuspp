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

#include <modbuspp/router.h>
#include "server_p.h"

namespace Modbus {

  class Router::Private : public Server::Private {

    public:
      Private (Router * q);
      virtual ~Private();
      virtual void setConfig (const nlohmann::json & config);
      virtual void checkConfig (const nlohmann::json & config,
                                std::vector<std::string> & warnings) const;

      virtual bool open();

      Master * addMaster (const std::string & name);

      std::map <std::string, std::shared_ptr<Master>> master;
      PIMP_DECLARE_PUBLIC (Router)
  };
}

/* ========================================================================== */
