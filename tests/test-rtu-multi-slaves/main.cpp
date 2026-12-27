// A RTU server with two slaves on the same serial line, made of two
// pseudo-terminals. It only works with our patch of libmodbus.
// This test code is in the public domain.
#include <modbuspp.h>
#include <atomic>
#include <chrono>
#include <thread>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>
#include "../check.h"

using namespace Modbus;

static std::atomic<int> rtsOn (0), rtsOff (0);

static void customRts (modbus_t *, int on) {
  on ? rtsOn++ : rtsOff++;
}

static int openPty (std::string & name) {
  int fd = posix_openpt (O_RDWR | O_NOCTTY);

  CHECK (fd >= 0 && grantpt (fd) == 0 && unlockpt (fd) == 0);
  name = ptsname (fd);
  return fd;
}

static int openRaw (const std::string & name) {
  // Kept open, so that the pseudo-terminal survives to a close
  int fd = open (name.c_str(), O_RDWR | O_NOCTTY);
  struct termios tio;

  CHECK (fd >= 0 && tcgetattr (fd, &tio) == 0);
  cfmakeraw (&tio);
  CHECK (tcsetattr (fd, TCSANOW, &tio) == 0);
  return fd;
}

int main () {
  std::string srvPort, mbPort;
  int a = openPty (srvPort), b = openPty (mbPort);
  int keepA = openRaw (srvPort), keepB = openRaw (mbPort);
  std::atomic<bool> stop (false);

  // The cable
  std::thread wire ([&] {
    struct pollfd fds[2] = { { a, POLLIN, 0 }, { b, POLLIN, 0 } };
    char buf[256];

    while (!stop) {
      if (poll (fds, 2, 50) > 0) {
        for (int i = 0; i < 2; i++) {
          if (fds[i].revents & POLLIN) {
            ssize_t n = read (fds[i].fd, buf, sizeof (buf));
            if (n > 0 && write (fds[1 - i].fd, buf, n) != n) {
              std::cerr << "short write" << std::endl;
            }
          }
        }
      }
    }
  });
  wire.detach(); // CHECK() exits without joining it

  Server srv (Rtu, srvPort, "19200E1");
  for (int id : { 10, 11 }) {
    BufferedSlave & s = srv.addSlave (id);
    s.setBlock (HoldingRegister, 2);
    CHECK (s.writeRegister (1, id * 100) == 1);
  }
  CHECK (srv.open());
  CHECK (srv.run());

  Master mb (Rtu, mbPort, "19200E1");
  for (int id : { 10, 11 }) {
    mb.addSlave (id);
  }
  CHECK (mb.open());
  for (int id : { 10, 11, 10 }) {
    uint16_t value = 0;
    CHECK (mb.slave (id).readRegisters (1, &value) == 1);
    CHECK (value == id * 100);
  }

  // The custom function drives the direction of the line
  CHECK (mb.rtu().setCustomRts (customRts));
  CHECK (mb.rtu().setRts (RtsUp));
  CHECK (mb.rtu().setRtsDelay (100));
  rtsOn = rtsOff = 0;
  uint16_t value = 0;
  CHECK (mb.slave (11).readRegisters (1, &value) == 1 && value == 1100);
  CHECK (rtsOn == 1 && rtsOff == 1);

  mb.close();
  srv.close();
  CHECK (!srv.isRunning());
  stop = true;
  std::this_thread::sleep_for (std::chrono::milliseconds (100));
  close (keepA);
  close (keepB);
  return 0;
}
