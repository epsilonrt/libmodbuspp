// The serial port of a master, then of a router, disappears between two
// exchanges and comes back, as when an USB adapter is unplugged.
// The program plays the slave (10) at the other end of a pseudo-terminal.
// This test code is in the public domain.
#include <modbuspp.h>
#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>
#include "../check.h"

using namespace Modbus;
typedef std::chrono::steady_clock Clock;

static const char * const portLink = "recovery-port";
static const char * const settings = "38400E1";

static double since (Clock::time_point t) {
  return std::chrono::duration<double> (Clock::now() - t).count();
}

static void sleepMs (int ms) {
  std::this_thread::sleep_for (std::chrono::milliseconds (ms));
}

// An adapter with a slave behind it: every register is 42
class Adapter {
  public:
    Adapter () : stop (false) {
      struct termios tio;

      fd = posix_openpt (O_RDWR | O_NOCTTY);
      CHECK (fd >= 0 && grantpt (fd) == 0 && unlockpt (fd) == 0);
      const std::string name (ptsname (fd));
      // macOS only accepts the settings on this side
      keep = open (name.c_str(), O_RDWR | O_NOCTTY);
      CHECK (keep >= 0 && tcgetattr (keep, &tio) == 0);
      cfmakeraw (&tio);
      CHECK (tcsetattr (keep, TCSANOW, &tio) == 0);
      unlink (portLink);
      CHECK (symlink (name.c_str(), portLink) == 0);
      slave = std::thread (&Adapter::run, this);
    }
    ~Adapter () {
      stop = true;
      slave.join();
      unlink (portLink);
      close (fd);
      close (keep);
    }

  private:
    void run () {
      uint8_t req[8];
      size_t len = 0;

      while (!stop) {
        struct pollfd p = { fd, POLLIN, 0 };

        if (poll (&p, 1, 20) > 0 && (p.revents & POLLIN)) {
          ssize_t n = read (fd, req + len, sizeof (req) - len);

          len += n > 0 ? n : 0;
          if (len == sizeof (req)) {
            uint8_t rsp[7] = { req[0], req[1], 2, 0, 42 };
            uint16_t crc = RtuLayer::crc16 (rsp, 5);

            rsp[5] = crc >> 8;
            rsp[6] = crc & 0xFF;
            CHECK (write (fd, rsp, sizeof (rsp)) == sizeof (rsp));
            len = 0;
          }
        }
      }
    }
    int fd;
    int keep;
    std::atomic<bool> stop;
    std::thread slave;
};

static bool readOk (Slave & slv) {
  uint16_t value = 0;

  return slv.readRegisters (1, &value) == 1 && value == 42;
}

int main () {
  // libmodbus may try forever
  alarm (40);

  {
    // A master tries until the port is back
    Adapter * adapter = new Adapter;
    Master mb (Rtu, portLink, settings);
    Slave & slv = mb.addSlave (10);

    CHECK (mb.setResponseTimeout (0.2));
    CHECK (mb.setRecoveryLink (true));
    CHECK (mb.open());
    CHECK (readOk (slv));

    delete adapter;
    std::thread plug ([&] { sleepMs (1000); adapter = new Adapter; });
    auto start = Clock::now();
    while (!readOk (slv)) {
      CHECK (since (start) < 5);
    }
    CHECK (since (start) >= 0.9);
    plug.join();
    CHECK (readOk (slv));
    mb.close();
    delete adapter;
  }
  {
    // A router replies to its client in any case, and it can be stopped
    Adapter * adapter = new Adapter;
    Router router (Tcp, "127.0.0.1", "15054");
    router.setRecoveryLink (true);
    Master & line = router.addMaster ("line", Rtu, portLink, settings);
    CHECK (line.setResponseTimeout (0.2));
    CHECK (line.setRecoveryLink (true));
    router.addSlave (10, &line);
    CHECK (router.open());
    CHECK (router.run());

    Master mb (Tcp, "127.0.0.1", "15054");
    Slave & slv = mb.addSlave (10);
    CHECK (mb.setResponseTimeout (3));
    CHECK (mb.open());
    CHECK (readOk (slv));

    delete adapter;
    for (int i = 0; i < 3; i++) {
      auto start = Clock::now();

      CHECK (!readOk (slv) && errno == EMBXGPATH);
      CHECK (since (start) < 1);
    }

    adapter = new Adapter;
    CHECK (readOk (slv));

    delete adapter;
    CHECK (!readOk (slv));
    auto start = Clock::now();
    mb.close();
    router.close();
    CHECK (since (start) < 1);
  }
  return 0;
}
