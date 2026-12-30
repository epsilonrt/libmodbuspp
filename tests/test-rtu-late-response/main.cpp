// A slave that responds after the response timeout of its master, then a broadcast
// request, to which nobody responds.
// The program plays the slaves at the other end of a pseudo-terminal.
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
typedef std::chrono::steady_clock Clock;

static void sleepMs (int ms) {
  std::this_thread::sleep_for (std::chrono::milliseconds (ms));
}

static double since (Clock::time_point t) {
  return std::chrono::duration<double> (Clock::now() - t).count();
}

// The slaves 10 and 11: the value of a register is 100 * slave + address
class Line {
  public:
    Line () : delay (0), damaged (false), answerAll (false), requests (0), stop (false) {
      struct termios tio;

      fd = posix_openpt (O_RDWR | O_NOCTTY);
      CHECK (fd >= 0 && grantpt (fd) == 0 && unlockpt (fd) == 0);
      port = ptsname (fd);
      keep = open (port.c_str(), O_RDWR | O_NOCTTY);
      CHECK (keep >= 0 && tcgetattr (keep, &tio) == 0);
      cfmakeraw (&tio);
      CHECK (tcsetattr (keep, TCSANOW, &tio) == 0);
      thread = std::thread (&Line::run, this);
    }
    ~Line () {
      stop = true;
      thread.join();
      close (fd);
      close (keep);
    }

    std::string port;
    std::atomic<int> delay;       // of the next response only, in ms
    std::atomic<bool> damaged;    // the next response has two bytes too many
    std::atomic<bool> answerAll;  // answers a broadcast request, unlike the standard
    std::atomic<int> requests;

  private:
    void run () {
      std::vector<uint8_t> req;

      while (!stop) {
        struct pollfd p = { fd, POLLIN, 0 };
        uint8_t buf[256];

        if (poll (&p, 1, 20) > 0 && (p.revents & POLLIN)) {
          const ssize_t n = read (fd, buf, sizeof (buf));

          req.insert (req.end(), buf, buf + (n > 0 ? n : 0));
          const size_t size = req.size() < 7 ? 8 :
                              req[1] == 15 || req[1] == 16 ? 9 + req[6] : req[1] == 22 ? 10 : 8;
          if (req.size() == size) {
            respond (req);
            req.clear();
          }
        }
      }
    }

    void respond (const std::vector<uint8_t> & req) {
      std::vector<uint8_t> rsp (req.begin(), req.begin() + (req[1] == 22 ? 8 : 6));

      requests++;
      if (req[0] > 11 || (req[0] == 0 && !answerAll)) {
        return;
      }
      if (req[1] == 3) {
        const int value = 100 * req[0] + req[3];
        rsp = { req[0], req[1], 2, uint8_t (value >> 8), uint8_t (value & 0xFF) };
      }
      const uint16_t crc = RtuLayer::crc16 (rsp.data(), rsp.size());
      rsp.push_back (crc >> 8);
      rsp.push_back (crc & 0xFF);
      if (damaged.exchange (false)) {
        rsp[3] ^= 0xFF;
        rsp.insert (rsp.end(), { 0x0A, 0x03 });
      }
      sleepMs (delay.exchange (0));
      CHECK (write (fd, rsp.data(), rsp.size()) == static_cast<ssize_t> (rsp.size()));
    }

    int fd;
    int keep;
    std::atomic<bool> stop;
    std::thread thread;
};

// Value of the register at the PDU address addr, or -1
static int value (Slave & slv, int addr) {
  uint16_t v = 0;

  return slv.readRegisters (addr + 1, &v) == 1 ? v : -1;
}

static void lateResponse (bool recovery) {
  Line line;
  Master mb (Rtu, line.port, "38400E1");
  Slave & s10 = mb.addSlave (10);
  Slave & s11 = mb.addSlave (11);
  Slave & absent = mb.addSlave (12);

  CHECK (mb.setResponseTimeout (0.2));
  CHECK (mb.setRecoveryLink (recovery));
  CHECK (mb.open());
  CHECK (value (s10, 1) == 1001);

  // The next request goes to the same slave, then to another one
  for (Slave * next : { &s10, &s11 }) {
    line.delay = 300;
    CHECK (value (s10, 2) == -1 && errno == ETIMEDOUT);
    for (int i = 3; i < 8; i++) {
      CHECK (value (*next, i) == 100 * next->number() + i);
    }
  }

  // The late response is already there
  line.delay = 300;
  CHECK (value (s10, 2) == -1);
  sleepMs (500);
  Clock::time_point t = Clock::now();
  CHECK (value (s10, 3) == 1003 && since (t) < 0.15);

  // A damaged response, followed by other bytes
  line.damaged = true;
  CHECK (value (s10, 2) == -1 && errno == EMBBADCRC);
  t = Clock::now();
  CHECK (value (s10, 3) == 1003 && since (t) < 0.15);

  // A slave that never responds: one more timeout, no more
  t = Clock::now();
  CHECK (value (absent, 1) == -1 && errno == ETIMEDOUT);
  CHECK (since (t) < 0.35);
  CHECK (value (s10, 3) == 1003);
  CHECK (since (t) < 0.65);
  mb.close();
}

static void broadcast (bool recovery) {
  Line line;
  Master mb (Rtu, line.port, "38400E1");
  Slave & all = mb.addSlave (0);
  Slave & s10 = mb.addSlave (10);
  const uint16_t words[3] = { 1, 2, 3 };
  const bool bits[10] = { true };

  CHECK (mb.setResponseTimeout (1.0));
  CHECK (mb.setRecoveryLink (recovery));
  CHECK (mb.open());

  Clock::time_point t = Clock::now();
  CHECK (all.writeRegister (1, 5) == 1);
  CHECK (all.writeCoil (1, true) == 1);
  CHECK (all.writeRegisters (1, words, 3) == 3);
  CHECK (all.writeCoils (1, bits, 10) == 10);
  // The slaves had the time to execute them
  CHECK (since (t) >= 0.75 && since (t) < 2.0);
  CHECK (line.requests == 4);
  CHECK (value (s10, 3) == 1003);
  CHECK (mb.responseTimeout() > 0.99);

  // A read request has no response either, and no value
  CHECK (value (all, 1) == -1 && errno == ETIMEDOUT);
  CHECK (value (s10, 4) == 1004);

  // Accepted, as before
  line.answerAll = true;
  t = Clock::now();
  CHECK (all.writeRegister (1, 5) == 1 && since (t) < 0.15);
  CHECK (value (s10, 5) == 1005);
  mb.close();
}

int main () {
  for (bool recovery : { false, true }) {
    lateResponse (recovery);
    broadcast (recovery);
  }
  return 0;
}
