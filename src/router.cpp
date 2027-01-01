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
#include "router_p.h"
#include "config.h"

using json = nlohmann::json;

namespace Modbus {

  // ---------------------------------------------------------------------------
  //
  //                         Router Class
  //
  // ---------------------------------------------------------------------------

  // ---------------------------------------------------------------------------
  Router::Router (Router::Private &dd) : Server (dd) {}

  // ---------------------------------------------------------------------------
  Router::Router () : Server (*new Private (this)) {}

  // ---------------------------------------------------------------------------
  Router::Router (Net net, const std::string & connection,
                  const std::string & settings) : Router () {
    PIMP_D (Router);

    d->setBackend (net, connection, settings);
  }

  // ---------------------------------------------------------------------------
  Router::Router (const std::string & jsonfile,
                  const std::string & key) : Router () {
    PIMP_D (Router);

    d->setConfigFromFile (jsonfile, key);
  }

  // ---------------------------------------------------------------------------
  Router::~Router() {}

  // ---------------------------------------------------------------------------
  void Router::close() {

    if (isOpen()) {
      PIMP_D (Router);

      Server::close();
      for (auto m : d->master) {

        m.second->close();
      }
    }
  }

  // ---------------------------------------------------------------------------
  bool Router::hasMaster (const std::string & name) const {
    PIMP_D (const Router);

    return d->master.count (name) > 0;
  }

  // ---------------------------------------------------------------------------
  Master & Router::addMaster (const std::string & name) {
    PIMP_D (Router);
    
    if (isOpen()) {

      throw std::logic_error ("Unable to add master when open !");
    }
    return *d->addMaster (name);
  }

  // ---------------------------------------------------------------------------
  Master & Router::addMaster (const std::string & name,
                              Net net, const std::string & connection,
                              const std::string & settings) {

    Master & m = addMaster (name);
    m.setBackend (net, connection, settings);
    return m;
  }

  // ---------------------------------------------------------------------------
  Master & Router::master (const std::string & name) {
    PIMP_D (Router);

    return *d->master.at (name);
  }

  // ---------------------------------------------------------------------------
  const Master & Router::master (const std::string & name) const {
    PIMP_D (const Router);

    return *d->master.at (name);
  }

  // ---------------------------------------------------------------------------
  Master * Router::masterPtr (const std::string & name) {
    PIMP_D (Router);

    return hasMaster (name) ? d->master.at (name).get() : nullptr;
  }

  // ---------------------------------------------------------------------------
  const Master * Router::masterPtr (const std::string & name) const {
    PIMP_D (const Router);

    return hasMaster (name) ? d->master.at (name).get() : nullptr;
  }

  // ---------------------------------------------------------------------------
  Master & Router::operator[] (const std::string & name) {
    PIMP_D (Router);

    return * d->master.at (name);
  }

  // ---------------------------------------------------------------------------
  const Master & Router::operator[] (const std::string & name) const {
    PIMP_D (const Router);

    return * d->master.at (name);
  }

  // ---------------------------------------------------------------------------
  const std::map <std::string, std::shared_ptr<Master>> & Router::masters() const {
    PIMP_D (const Router);

    return d->master;
  }

  // ---------------------------------------------------------------------------
  //
  //                         Router::Private Class
  //
  // ---------------------------------------------------------------------------

  // ---------------------------------------------------------------------------
  Router::Private::Private (Router * q) : Server::Private (q) {}

  // ---------------------------------------------------------------------------
  Router::Private::~Private() = default;

  // ---------------------------------------------------------------------------
  // virtual
  void Router::Private::setConfig (const nlohmann::json & config) {
    PIMP_Q (Router);

    Json::setConfig (q, config);
  }

  // ---------------------------------------------------------------------------
  // virtual
  void Router::Private::checkConfig (const nlohmann::json & config,
                                     std::vector<std::string> & warnings) const {
    std::map<int, size_t> owner; // index of the master of each slave

    Json::checkDevice (config, { "masters", "max-clients" }, "", warnings);
    for (size_t i = 0; config.contains ("masters") && i < config["masters"].size(); i++) {
      const json & m = config["masters"][i];
      const std::string place = "masters[" + std::to_string (i) + "]: ";

      Json::checkDevice (m, { "slaves" }, place, warnings);
      Json::checkSlaves (m, place, warnings);
      for (size_t k = 0; m.contains ("slaves") && k < m["slaves"].size(); k++) {
        const int id = Json::get<int> (m["slaves"][k], "id");
        const auto previous = owner.find (id);

        if (previous != owner.end() && previous->second != i) {

          warnings.push_back (place + "slaves[" + std::to_string (k) + "]: the slave " +
                              std::to_string (id) + " is also in masters[" +
                              std::to_string (previous->second) + "], which is not used for it");
        }
        owner[id] = i;
      }
    }
  }

  // ---------------------------------------------------------------------------
  // virtual
  bool Router::Private::open() {

    bool isOk = true;
    for (auto m : master) {

      if (isOk && !m.second->open()) {

        openError = m.second->openError();
        isOk = false;
      }
    }

    if (isOk) {

      isOk = Server::Private::open();
    }

    if (!isOk) {
      const int savedErrno = errno;

      for (auto m : master) {

        m.second->close();
      }
      errno = savedErrno;
    }
    return isOk;
  }

  // ---------------------------------------------------------------------------
  Master * Router::Private::addMaster (const std::string & name) {

    std::shared_ptr<Master> m = std::make_shared<Master> ();

    if (master.count (name)) {

      // The slaves of the replaced master now belong to the new one
      for (auto & s : slave) {

        if (s.second->device() == master[name].get()) {

          s.second->setDevice (m.get());
        }
      }
    }
    master[name] = m;
    return m.get();
  }

  // ---------------------------------------------------------------------------
  //
  //                         Modbus::Json Namespace
  //
  // ---------------------------------------------------------------------------
  namespace Json {

    // -------------------------------------------------------------------------
    void setConfig (Router * router, const nlohmann::json & j) {

      setConfig (reinterpret_cast<Device *> (router), j);

      int max;
      if (get (j, "max-clients", max)) {

        router->setMaxClients (max);
      }
      forEach (j, "masters", [router] (const nlohmann::json & mconfig) {
        Master * mb = & router->addMaster (get<std::string> (mconfig, "name"));

        setConfig (reinterpret_cast<Device *> (mb), mconfig);
        forEach (mconfig, "slaves", [router, mb] (const nlohmann::json & sconfig) {

          setConfig (& router->addSlave (get<int> (sconfig, "id"), mb), sconfig);
        });
      });
    }
  }
}
/* ========================================================================== */
