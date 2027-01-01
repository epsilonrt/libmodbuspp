// Server::poll() and the errors of the serial port. The request is received by
// another thread, which has its own errno: the one of the program means nothing.
// The program plays the master at the other end of a pseudo-terminal.
// This test code is in the public domain.
#include <modbuspp.h>
#include <chrono>
#include <string>
#include <vector>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>
#include "../check.h"

using namespace Modbus;
typedef std::chrono::steady_clock Clock;
typedef std::vector<uint8_t> Bytes;

static const char * const portLink = "poll-port";

static double since (Clock::time_point t) {
  return std::chrono::duration<double> (Clock::now() - t).count();
}

// The serial port of the server, which can be unplugged
class Adapter {
  public:
    Adapter () {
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
    }
    ~Adapter () {
      unlink (portLink);
      close (fd);
      close (keep);
    }
    // Reads the register 1 of the slave 10
    void request (bool goodCrc = true) {
      uint8_t b[8] = { 10, 3, 0, 0, 0, 1 };
      const uint16_t crc = RtuLayer::crc16 (b, 6);

      b[6] = crc >> 8;
      b[7] = (crc & 0xFF) ^ (goodCrc ? 0 : 1);
      CHECK (write (fd, b, sizeof (b)) == sizeof (b));
    }
    bool hasResponse () {
      struct pollfd p = { fd, POLLIN, 0 };
      uint8_t b[16];

      return ::poll (&p, 1, 50) == 1 && (p.revents & POLLIN) && read (fd, b, sizeof (b)) > 0;
    }

  private:
    int fd;
    int keep;
};

// Calls poll() for some time, with a misleading errno.
// Returns the first error, or 0
static int pollFor (Server & srv, double seconds, int staleErrno) {
  const auto start = Clock::now();

  while (since (start) < seconds) {
    errno = staleErrno;
    if (srv.poll (20) < 0) {
      return errno;
    }
  }
  return 0;
}

int main () {
  alarm (40);

  for (const int stale : { 0, ETIMEDOUT }) {
    for (const bool recovery : { false, true }) {
      Adapter * adapter = new Adapter;
      Server srv (Rtu, portLink, "38400E1");
      srv.addSlave (10).setBlock (HoldingRegister, 1);
      srv.setRecoveryLink (recovery);
      std::string events;
      srv.setEventHandler ([&] (const ServerEvent & e) {
        CHECK (e.name == portLink);
        events += e.type == ServerEvent::LinkLost ? "lost " :
                  e.type == ServerEvent::LinkRestored ? "restored " : "other ";
      });
      CHECK (srv.open());

      adapter->request();
      CHECK (pollFor (srv, 0.1, stale) == 0);
      CHECK (adapter->hasResponse());

      // A damaged request: the port is still good, it must not be opened again.
      // Without its name, a new opening would fail.
      unlink (portLink);
      adapter->request (false);
      const int error = pollFor (srv, 0.3, stale);
      CHECK (error == 0 || error == EMBBADCRC);
      adapter->request();
      CHECK (pollFor (srv, 0.1, stale) == 0);
      CHECK (adapter->hasResponse());

      // Unplugged
      delete adapter;
      const int lost = pollFor (srv, 0.3, stale);
      CHECK (lost != 0 && lost != ETIMEDOUT && lost < EMBXILFUN);

      // Plugged again: the server tries every second
      adapter = new Adapter;
      const auto start = Clock::now();
      bool answered = false;
      while (!answered && since (start) < (recovery ? 2.5 : 0.5)) {
        adapter->request();
        pollFor (srv, 0.1, stale);
        answered = adapter->hasResponse();
      }
      CHECK (answered == recovery);
      // Nothing for the damaged request, and a loss is told only once
      CHECK (events == (recovery ? "lost restored " : "lost "));
      srv.close();
      delete adapter;
    }
  }
  return 0;
}
