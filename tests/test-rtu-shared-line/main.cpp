// A RTU server, or router, which shares its line with another slave.
// The program plays the master and the other slave (32) at the other end of a
// pseudo-terminal: the server sees both the requests and the responses.
// This test code is in the public domain.
#include <modbuspp.h>
#include <chrono>
#include <string>
#include <thread>
#include <vector>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>
#include "../check.h"

using namespace Modbus;
typedef std::vector<uint8_t> Bytes;

static const char * const portLink = "shared-line-port";
static const char * const settings = "38400E1";

// One end of the line. The server opens it by a link, as the name of the port of
// an adapter in /dev/serial/by-id
class Line {
  public:
    Line () {
      struct termios tio;

      fd = posix_openpt (O_RDWR | O_NOCTTY);
      CHECK (fd >= 0 && grantpt (fd) == 0 && unlockpt (fd) == 0);
      const std::string name (ptsname (fd));
      keep = open (name.c_str(), O_RDWR | O_NOCTTY);
      CHECK (keep >= 0 && tcgetattr (keep, &tio) == 0);
      cfmakeraw (&tio);
      CHECK (tcsetattr (keep, TCSANOW, &tio) == 0);
      unlink (portLink);
      CHECK (symlink (name.c_str(), portLink) == 0);
    }
    ~Line () {
      unlink (portLink);
      close (keep);
      close (fd);
    }

    void send (const Bytes & b) {
      CHECK (write (fd, b.data(), b.size()) == (ssize_t) b.size());
    }

    // Returns the bytes received, until nothing comes for ms
    Bytes receive (size_t max, int ms) {
      Bytes b;
      struct pollfd p = { fd, POLLIN, 0 };

      while (b.size() < max && poll (&p, 1, ms) == 1) {
        uint8_t buf[256];
        ssize_t n = read (fd, buf, sizeof (buf));

        CHECK (n > 0);
        b.insert (b.end(), buf, buf + n);
      }
      return b;
    }

  private:
    int fd, keep;
};

static void ms (int t) {
  std::this_thread::sleep_for (std::chrono::milliseconds (t));
}

static Bytes frame (Bytes b) {
  uint16_t crc = RtuLayer::crc16 (b.data(), b.size());

  b.push_back (crc >> 8);
  b.push_back (crc & 0xFF);
  return b;
}

static Bytes operator+ (Bytes a, const Bytes & b) {
  a.insert (a.end(), b.begin(), b.end());
  return a;
}

static Bytes damaged (Bytes b) {
  b[b.size() / 2] ^= 0x55;
  return b;
}

// Exchanges with the other slave
static const Bytes read32 = frame ({ 32, 3, 0, 0, 0, 8 });
static const Bytes data32 = frame ({ 32, 3, 16, 0, 0, 0, 0, 0x99, 0x9A, 0x42, 0x96,
                                     0x33, 0x33, 0x43, 0x2D, 0x9F, 0x5C, 0x44, 0x22 });
static const Bytes error32 = frame ({ 32, 0x83, 2 });

// The server must answer to its slave
static void ours (Line & line, uint8_t id, uint8_t value, const Bytes & before = Bytes()) {
  const Bytes expected = frame ({ id, 3, 2, 0, value });

  line.send (before + frame ({ id, 3, 0, 1, 0, 1 }));
  CHECK (line.receive (expected.size(), 1000) == expected);
}

// The same when the port has just come back: the requests sent before the server
// opens it again are discarded, a master must repeat them
static void oursAgain (Line & line, uint8_t id, uint8_t value) {
  const Bytes expected = frame ({ id, 3, 2, 0, value });
  Bytes answer;

  for (int i = 0; i < 10 && answer.empty(); i++) {
    line.send (frame ({ id, 3, 0, 1, 0, 1 }));
    answer = line.receive (expected.size(), 1000);
  }
  CHECK (answer == expected);
}

static void sharedLine (Line & line, uint8_t id, uint8_t value) {
  // The other slave answers, sometimes in the same block as the next request:
  // the USB adapters group the bytes received
  for (int i = 0; i < 10; i++) {
    line.send (read32);
    ms (3);
    line.send (data32);
    ms (3);
    ours (line, id, value);
    line.send (read32);
    ms (3);
    ours (line, id, value, data32);
  }

  // It refuses the request
  line.send (read32);
  ms (3);
  ours (line, id, value, error32);

  // It does not answer: the next request is for us, then for another slave
  for (int i = 0; i < 3; i++) {
    line.send (read32);
    ms (5);
    ours (line, id, value);
  }
  line.send (read32);
  ms (5);
  line.send (frame ({ 33, 3, 0, 0, 0, 1 }));
  ms (3);
  ours (line, id, value, frame ({ 33, 3, 2, 0, 1 }));

  // The master repeats its request
  const Bytes requests[] = {
    read32, frame ({ 32, 3, 1, 0, 0, 8 }), frame ({ 32, 4, 2, 0, 0, 8 }),
    frame ({ 32, 3, 0x20, 0, 0, 8 }), frame ({ 32, 1, 4, 0, 0, 8 })
  };
  for (const Bytes & r : requests) {
    line.send (r);
    ms (5);
    line.send (r);
    ms (5);
    line.send (r[1] == 3 ? data32 : frame ({ 32, r[1], 2, 0, 1 }));
    ms (3);
    ours (line, id, value);
  }
  const Bytes write32 = frame ({ 32, 16, 0, 0, 0, 2, 4, 1, 2, 3, 4 });
  line.send (write32);
  ms (5);
  line.send (write32);
  ms (3);
  ours (line, id, value, frame ({ 32, 16, 0, 0, 0, 2 }));

  // A damaged response, request, or a function that libmodbus does not know
  const Bytes noise[] = {
    read32 + damaged (data32), read32 + damaged (error32), damaged (read32),
    damaged (read32) + data32,
    frame ({ 32, 0x2B, 14, 1, 0 }) + frame ({ 32, 0x2B, 14, 1, 1, 0, 0, 1, 0, 2, 65, 66 }),
    Bytes ({ 0xFF }), Bytes ({ 0, 0, 0 })
  };
  for (const Bytes & n : noise) {
    line.send (n);
    ms (600); // an incomplete message ends after the byte timeout
    ours (line, id, value);
  }

  // Never an answer in place of another slave
  line.send (read32);
  CHECK (line.receive (1, 100).empty());
  line.send (data32);
  CHECK (line.receive (1, 100).empty());
  ours (line, id, value);
}

static void addTable (BufferedSlave & s, uint8_t value) {
  CHECK (s.setBlock (HoldingRegister, 2) == 2);
  CHECK (s.writeRegister (2, value) == 1);
}

int main () {
  const std::string port = std::string ("./") + portLink;

  // A server with two slaves
  {
    Line line;
    Server srv (Rtu, port, settings);
    addTable (srv.addSlave (10), 110);
    addTable (srv.addSlave (11), 111);
    CHECK (srv.open() && srv.run());
    sharedLine (line, 10, 110);
    ours (line, 11, 111);
    srv.close();
  }

  // A router: the line is on the side of its master
  {
    Line line;
    Server device (Tcp, "127.0.0.1", "15041");
    device.setRecoveryLink (true);
    addTable (device.addSlave (20), 120);
    CHECK (device.open() && device.run());

    Router router (Rtu, port, settings);
    Master & m = router.addMaster ("tcp", Tcp, "127.0.0.1", "15041");
    router.addSlave (20, &m);
    addTable (router.addSlave (10), 110);
    CHECK (router.open() && router.run());
    sharedLine (line, 20, 120);
    ours (line, 10, 110);
    router.close();
    device.close();
  }

  // A callback that answers for the slaves that are not declared
  {
    Line line;
    Server srv (Rtu, port, settings);
    addTable (srv.addSlave (10), 110);
    static int sent = 0;
    srv.setMessageCallback ([] (Message * req, Device * dev) {
      if (req->slave() == 40) {
        Response rsp (*req);
        rsp.setSize (1);
        rsp.setByteCount (2);
        rsp.setRegisterValue (0, 140);
        sent = dev->sendRawMessage (rsp, true);
      }
      return 0;
    });
    CHECK (srv.open() && srv.run());
    for (int i = 0; i < 5; i++) {
      ours (line, 40, 140);
      ours (line, 10, 110);
    }
    // It sees the requests to all the slaves, but must not disturb them
    sharedLine (line, 10, 110);
    ours (line, 40, 140);
    srv.close();
    CHECK (sent == 7);
  }

  // The port disappears, then comes back
  {
    Server srv (Rtu, port, settings);
    addTable (srv.addSlave (10), 110);
    CHECK (srv.setRecoveryLink (true));
    {
      Line line;
      CHECK (srv.open() && srv.run());
      ours (line, 10, 110);
    }
    ms (300);
    CHECK (srv.isRunning());
    {
      Line line;
      oursAgain (line, 10, 110);
      ours (line, 10, 110);
    }
    ms (300);
    // It must stop, even without its port
    auto start = std::chrono::steady_clock::now();
    srv.close();
    CHECK (std::chrono::steady_clock::now() - start < std::chrono::seconds (1));
    CHECK (!srv.isRunning());
  }
  return 0;
}
