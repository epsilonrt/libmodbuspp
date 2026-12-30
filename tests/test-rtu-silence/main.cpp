// Checks the silence before each RTU frame sent, seen from the other end of the
// line, a pseudo-terminal: it answers at once, unlike a USB adapter.
// This test code is in the public domain.
#include <modbuspp.h>
#include <algorithm>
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
typedef std::chrono::steady_clock Clock;

static const int Count = 20;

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

// Reads a frame of size bytes, returns the arrival time of its first byte
static Clock::time_point readFrame (int fd, uint8_t * buf, size_t size) {
  Clock::time_point first;

  for (size_t n = 0; n < size;) {
    struct pollfd p = { fd, POLLIN, 0 };
    CHECK (poll (&p, 1, 5000) == 1);
    if (n == 0) {
      first = Clock::now();
    }
    ssize_t r = read (fd, buf + n, size - n);
    CHECK (r > 0);
    n += r;
  }
  return first;
}

static void writeFrame (int fd, std::vector<uint8_t> frame) {
  uint16_t crc = RtuLayer::crc16 (frame.data(), frame.size());

  frame.push_back (crc >> 8);
  frame.push_back (crc & 0xFF);
  CHECK (write (fd, frame.data(), frame.size()) == (ssize_t) frame.size());
}

static long us (Clock::duration d) {
  return std::chrono::duration_cast<std::chrono::microseconds> (d).count();
}

// Shortest silence between a response and the next request
static long masterSilence (const std::string & settings, bool raw) {
  std::string port;
  int fd = openPty (port), keep = openRaw (port);
  long shortest = 1000000;

  std::thread slave ([&] {
    Clock::time_point last;
    for (int i = 0; i < Count; i++) {
      uint8_t req[8];
      Clock::time_point t = readFrame (fd, req, sizeof (req));
      if (i > 0) {
        shortest = std::min (shortest, us (t - last));
      }
      last = Clock::now();
      writeFrame (fd, { 1, 4, 2, 0x12, 0x34 });
    }
  });

  Master mb (Rtu, port, settings);
  Slave & slv = mb.addSlave (1);
  CHECK (mb.open());
  for (int i = 0; i < Count; i++) {
    if (raw) {
      const uint8_t req[] = { 1, 4, 0, 0, 0, 1 };
      uint8_t rsp[MODBUS_RTU_MAX_ADU_LENGTH];
      CHECK (mb.sendRawRequest (req, sizeof (req)) == 8);
      CHECK (mb.receiveResponse (rsp) == 7);
    }
    else {
      uint16_t value = 0;
      CHECK (slv.readInputRegisters (1, &value) == 1 && value == 0x1234);
    }
  }
  slave.join();
  mb.close();
  close (keep);
  close (fd);
  return shortest;
}

// Shortest silence between a request and its response
static long serverSilence (const std::string & settings) {
  std::string port;
  int fd = openPty (port), keep = openRaw (port);
  long shortest = 1000000;

  Server srv (Rtu, port, settings);
  srv.addSlave (1).setBlock (InputRegister, 1);
  CHECK (srv.open() && srv.run());
  for (int i = 0; i < 5; i++) {
    uint8_t rsp[7];
    // The server looks at the line every 100 ms: it must be waiting
    std::this_thread::sleep_for (std::chrono::milliseconds (150));
    Clock::time_point t = Clock::now();
    writeFrame (fd, { 1, 4, 0, 0, 0, 1 });
    shortest = std::min (shortest, us (readFrame (fd, rsp, sizeof (rsp)) - t));
  }
  srv.close();
  close (keep);
  close (fd);
  return shortest;
}

// A USB adapter gives the last bytes seen on the line while its port was closed
// a few milliseconds after the opening: they are not the start of the response.
// Checks that the opening waits for them, then that they are discarded.
// Only the shortest times are checked: the computer may be slow at any time.
static void staleBytes () {
  std::string port;
  int fd = openPty (port), keep = openRaw (port);
  long first = 1000000, second = 1000000;

  Master mb (Rtu, port, "38400E1");
  Slave & slv = mb.addSlave (1);
  for (int opening = 0; opening < 5; opening++) {
    const uint8_t stale[] = { 0, 0x17 };

    CHECK (write (fd, stale, sizeof (stale)) == sizeof (stale));
    const Clock::time_point start = Clock::now();
    std::thread line ([&] {
      uint8_t req[8];

      first = std::min (first, us (readFrame (fd, req, sizeof (req)) - start));
      writeFrame (fd, { 1, 4, 2, 0x12, 0x34 });
      readFrame (fd, req, sizeof (req));
      writeFrame (fd, { 1, 4, 2, 0x12, 0x34 });
    });
    CHECK (mb.open());
    for (int i = 0; i < 2; i++) {
      uint16_t value = 0;
      const Clock::time_point t = Clock::now();

      CHECK (slv.readInputRegisters (1, &value) == 1 && value == 0x1234);
      if (i == 1) {
        second = std::min (second, us (Clock::now() - t));
      }
    }
    line.join();
    mb.close();
  }
  close (keep);
  close (fd);
  std::cout << "first request " << first << " us after the opening, second exchange "
            << second << " us" << std::endl;
  CHECK (first >= 30000);
  CHECK (second < 25000); // only the opening waits
}

// The same bytes may hold a whole request: a server must not run it when it starts.
static void staleRequest () {
  std::string port;
  int fd = openPty (port), keep = openRaw (port);

  Server srv (Rtu, port, "38400E1");
  srv.addSlave (1).setBlock (HoldingRegister, 1);
  for (int opening = 0; opening < 5; opening++) {
    uint8_t rsp[7];

    writeFrame (fd, { 1, 6, 0, 0, 0x12, 0x34 }); // writes 0x1234 to the register 1
    CHECK (srv.open() && srv.run());
    std::this_thread::sleep_for (std::chrono::milliseconds (150));
    // Its response would come before this one
    writeFrame (fd, { 1, 3, 0, 0, 0, 1 });
    readFrame (fd, rsp, sizeof (rsp));
    CHECK (rsp[1] == 3 && rsp[2] == 2 && rsp[3] == 0 && rsp[4] == 0);
    srv.close();
  }
  close (keep);
  close (fd);
}

int main () {
  struct { const char * settings; long min; } lines[] = {
    { "9600E1", 4010 }, // 3.5 characters of 11 bits
    { "9600N1", 4010 }, // also 11 bits, as the specification requires
    { "19200E1", 2005 },
    { "38400E1", 1750 }, // fixed above 19200
    { "115200N2", 1750 }
  };
  bool ok = true;

  staleBytes();
  staleRequest();

  for (const auto & l : lines) {
    long read = masterSilence (l.settings, false);
    long raw = masterSilence (l.settings, true);
    long server = serverSilence (l.settings);

    std::cout << l.settings << ": at least " << l.min << " us expected, read " << read
              << ", raw request " << raw << ", server " << server << std::endl;
    ok = ok && read >= l.min && raw >= l.min && server >= l.min;
  }
  CHECK (ok);
  return 0;
}
