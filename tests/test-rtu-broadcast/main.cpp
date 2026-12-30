// A write request to the address 0 is executed by all the slaves of a RTU server,
// which do not answer.
// This test code is in the public domain.
#include <modbuspp.h>
#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>
#include "../check.h"

using namespace Modbus;
typedef std::vector<uint8_t> Bytes;

static void send (int fd, Bytes b) {
  const uint16_t crc = RtuLayer::crc16 (b.data(), b.size());

  b.push_back (crc >> 8);
  b.push_back (crc & 0xFF);
  CHECK (write (fd, b.data(), b.size()) == static_cast<ssize_t> (b.size()));
}

static Bytes receive (int fd, size_t size, int timeout) {
  Bytes b;
  struct pollfd p = { fd, POLLIN, 0 };

  while (b.size() < size && poll (&p, 1, timeout) == 1) {
    uint8_t buf[256];
    const ssize_t n = read (fd, buf, sizeof (buf));
    CHECK (n > 0);
    b.insert (b.end(), buf, buf + n);
  }
  return b;
}

// Sends a broadcast: no answer
static void broadcast (int fd, const Bytes & b) {
  send (fd, b);
  CHECK (receive (fd, 1, 200).empty());
}

static int value (int fd, uint8_t id, uint8_t addr) {
  send (fd, { id, 3, 0, addr, 0, 1 });
  const Bytes b = receive (fd, 7, 2000);
  CHECK (b.size() == 7 && b[0] == id && b[1] == 3);
  return (b[3] << 8) + b[4];
}

int main () {
  static std::atomic<int> before (0), after (0), others (0);
  const int fd = posix_openpt (O_RDWR | O_NOCTTY);
  CHECK (fd >= 0 && grantpt (fd) == 0 && unlockpt (fd) == 0);
  const std::string name = ptsname (fd);
  const int keep = open (name.c_str(), O_RDWR | O_NOCTTY);
  struct termios tio;
  CHECK (keep >= 0 && tcgetattr (keep, &tio) == 0);
  cfmakeraw (&tio);
  CHECK (tcsetattr (keep, TCSANOW, &tio) == 0);

  Server srv (Rtu, name, "38400E1");
  for (int id : { 10, 11 }) {
    BufferedSlave & s = srv.addSlave (id);
    CHECK (s.setBlock (HoldingRegister, 4) == 4 && s.setBlock (Coil, 4) == 4);
    s.setBeforeReplyCallback ([] (Message *, Device *) { before++; return 0; });
    s.setAfterReplyCallback ([] (Message *, Device *) { after++; return 0; });
  }
  CHECK (srv.open() && srv.run());
  std::this_thread::sleep_for (std::chrono::milliseconds (100));

  broadcast (fd, { 0, 6, 0, 0, 0x12, 0x34 });
  CHECK (before == 2 && after == 2);
  broadcast (fd, { 0, 16, 0, 1, 0, 2, 4, 0, 7, 0, 8 });
  broadcast (fd, { 0, 5, 0, 1, 0xFF, 0 });
  for (uint8_t id : { 10, 11 }) {
    CHECK (value (fd, id, 0) == 0x1234 && value (fd, id, 1) == 7 && value (fd, id, 2) == 8);
    send (fd, { id, 1, 0, 1, 0, 1 });
    CHECK (receive (fd, 6, 2000).at (3) == 1);
  }

  // A read request has no sense, an address out of the block is refused silently
  before = 0;
  broadcast (fd, { 0, 3, 0, 0, 0, 1 });
  CHECK (before == 0);
  broadcast (fd, { 0, 6, 0, 50, 0, 1 });
  CHECK (value (fd, 10, 0) == 0x1234);
  srv.close();

  // The callback for the slaves that are not declared still receives it
  srv.setMessageCallback ([] (Message * req, Device *) { others += req->slave() == 0; return 0; });
  CHECK (srv.open() && srv.run());
  std::this_thread::sleep_for (std::chrono::milliseconds (100));
  broadcast (fd, { 0, 6, 0, 3, 0, 9 });
  CHECK (others == 1 && value (fd, 11, 3) == 9);
  srv.close();
  return 0;
}
