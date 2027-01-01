// The events of a server and of a router: clients, and links lost and restored,
// with poll() and with run().
// This test code is in the public domain.
#include <modbuspp.h>
#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "../check.h"

using namespace Modbus;
typedef std::chrono::steady_clock Clock;

// The events received, each one as a short text
class Events {
  public:
    explicit Events (Server & srv) : elsewhere (false), owner (std::this_thread::get_id()) {
      srv.setEventHandler ([this] (const ServerEvent & e) {
        static const char * const names[] = { "+client", "-client", "lost", "restored" };
        std::lock_guard<std::mutex> lock (mutex);

        std::cout << names[e.type] << " " << e.name << ": " << e.reason << std::endl;
        list.push_back (names[e.type]);
        links.push_back (e.name);
        elsewhere = elsewhere || std::this_thread::get_id() != owner;
        throw std::runtime_error ("ignored");
      });
    }
    std::string text () {
      std::lock_guard<std::mutex> lock (mutex);
      std::string s;

      for (const auto & e : list) {
        s += (s.empty() ? "" : " ") + e;
      }
      return s;
    }
    std::string link (size_t i) {
      std::lock_guard<std::mutex> lock (mutex);

      return links.at (i);
    }
    std::atomic<bool> elsewhere; // called by another thread than the one of the test

  private:
    std::mutex mutex;
    std::vector<std::string> list;
    std::vector<std::string> links;
    const std::thread::id owner;
};

// Serves until the events are those expected
static void wait (Server & srv, Events & events, const std::string & expected, bool polling) {
  const auto start = Clock::now();

  while (events.text() != expected && Clock::now() - start < std::chrono::seconds (5)) {
    if (polling) {
      srv.poll (20);
    }
    else {
      std::this_thread::sleep_for (std::chrono::milliseconds (20));
    }
  }
  if (events.text() != expected) {
    std::cerr << "received: " << events.text() << std::endl;
  }
  CHECK (events.text() == expected);
}

static bool startsWith (const std::string & s, const std::string & start) {
  return s.compare (0, start.size(), start) == 0;
}

static void clients (bool polling, bool recovery) {
  Server srv (Tcp, "127.0.0.1", "15091");
  Events events (srv);
  srv.addSlave (10).setBlock (HoldingRegister, 1);
  srv.setMaxClients (2);
  srv.setRecoveryLink (recovery);
  CHECK (srv.open());
  CHECK (polling || srv.run());

  bool caught = false;
  try {
    srv.setEventHandler (nullptr);
  }
  catch (const std::logic_error &) {
    caught = true;
  }
  CHECK (caught);

  Master a (Tcp, "127.0.0.1", "15091"), b (Tcp, "127.0.0.1", "15091"), c (Tcp, "127.0.0.1", "15091");
  CHECK (a.open());
  wait (srv, events, "+client", polling);
  CHECK (startsWith (events.link (0), "127.0.0.1:"));
  CHECK (b.open());
  wait (srv, events, "+client +client", polling);
  b.close();
  wait (srv, events, "+client +client -client", polling);
  CHECK (events.link (2) == events.link (1));
  CHECK (b.open());
  wait (srv, events, "+client +client -client +client", polling);
  CHECK (c.open()); // takes the place of a
  wait (srv, events, "+client +client -client +client -client +client", polling);
  CHECK (events.link (4) == events.link (0));
  CHECK (events.elsewhere == !polling);
  srv.close(); // the program knows it: no event
  CHECK (events.text() == "+client +client -client +client -client +client");
}

static void masters () {
  Server * target = new Server (Tcp, "127.0.0.1", "15092");
  target->addSlave (10).setBlock (HoldingRegister, 1);
  CHECK (target->open() && target->run());

  Router router (Tcp, "127.0.0.1", "15091");
  Events events (router);
  Master & line = router.addMaster ("line", Tcp, "127.0.0.1", "15092");
  line.setResponseTimeout (0.3);
  line.setRecoveryLink (true);
  router.addSlave (10, &line);
  CHECK (router.open() && router.run());

  Master mb (Tcp, "127.0.0.1", "15091");
  Slave & slv = mb.addSlave (10);
  uint16_t value;
  mb.setResponseTimeout (3);
  CHECK (mb.open());
  CHECK (slv.readRegisters (1, &value) == 1);
  wait (router, events, "+client", false);

  delete target;
  for (int i = 0; i < 3; i++) { // told only once
    CHECK (slv.readRegisters (1, &value) == -1);
  }
  wait (router, events, "+client lost", false);
  CHECK (events.link (1) == "127.0.0.1:15092");

  target = new Server (Tcp, "127.0.0.1", "15092");
  target->addSlave (10).setBlock (HoldingRegister, 1);
  CHECK (target->open() && target->run());
  CHECK (slv.readRegisters (1, &value) == 1);
  wait (router, events, "+client lost restored", false);
  CHECK (events.link (2) == "127.0.0.1:15092");

  router.close();
  delete target;
}

int main () {
  for (const bool polling : { true, false }) {
    for (const bool recovery : { true, false }) {
      clients (polling, recovery);
    }
  }
  masters();
  return 0;
}
