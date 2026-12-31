// A server that responds after the response timeout of its master.
// The program plays the server, with a socket.
// This test code is in the public domain.
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#define closesocket close
typedef int SOCKET;
#endif
#include <modbuspp.h>
#include <atomic>
#include <chrono>
#include <cstring>
#include <thread>
#include "../check.h"

using namespace Modbus;

static const int port = 15060;

static void sleepMs (int ms) {
  std::this_thread::sleep_for (std::chrono::milliseconds (ms));
}

// The value of a register is its address in the protocol
class LateServer {
  public:
    LateServer () : delay (0), split (false) {
      struct sockaddr_in addr;
      int on = 1;

      memset (&addr, 0, sizeof (addr));
      addr.sin_family = AF_INET;
      addr.sin_port = htons (port);
      addr.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
      listener = socket (AF_INET, SOCK_STREAM, 0);
      setsockopt (listener, SOL_SOCKET, SO_REUSEADDR, (const char *) &on, sizeof (on));
      CHECK (bind (listener, (struct sockaddr *) &addr, sizeof (addr)) == 0);
      CHECK (listen (listener, 1) == 0);
      thread = std::thread (&LateServer::run, this);
    }
    // The master must be closed before
    ~LateServer () {
      thread.join();
      closesocket (listener);
    }

    std::atomic<int> delay;   // of the next response only, in ms
    std::atomic<bool> split;  // this delay is in the middle of the response

  private:
    void run () {
      SOCKET s = accept (listener, nullptr, nullptr);
      char req[12];

      while (recv (s, req, sizeof (req), MSG_WAITALL) == sizeof (req)) {
        char rsp[11] = { req[0], req[1], 0, 0, 0, 5, req[6], req[7], 2, req[8], req[9] };
        const int ms = delay.exchange (0);
        const int first = split.exchange (false) ? 9 : 0;

        send (s, rsp, first, 0);
        sleepMs (ms);
        send (s, rsp + first, sizeof (rsp) - first, 0);
      }
      closesocket (s);
    }

    SOCKET listener;
    std::thread thread;
};

int main () {
#ifdef _WIN32
  WSADATA data;
  CHECK (WSAStartup (MAKEWORD (2, 2), &data) == 0);
#endif
  LateServer server;
  Master mb (Tcp, "127.0.0.1", std::to_string (port));
  Slave & slv = mb.addSlave (1);
  uint16_t value;

  CHECK (mb.setResponseTimeout (0.3));
  CHECK (mb.open());
  slv.setPduAddressing (true);
  CHECK (slv.readRegisters (7, &value) == 1 && value == 7);

  // The next request is sent before the late response
  server.delay = 450;
  CHECK (slv.readRegisters (10, &value) == -1 && errno == ETIMEDOUT);
  for (int i = 11; i < 20; i++) {
    CHECK (slv.readRegisters (i, &value) == 1 && value == i);
  }

  // It is sent after the late response
  server.delay = 400;
  CHECK (slv.readRegisters (20, &value) == -1 && errno == ETIMEDOUT);
  sleepMs (200);
  for (int i = 21; i < 30; i++) {
    CHECK (slv.readRegisters (i, &value) == 1 && value == i);
  }

  // Two late responses in a row
  server.delay = 1000;
  CHECK (slv.readRegisters (30, &value) == -1 && errno == ETIMEDOUT);
  CHECK (slv.readRegisters (31, &value) == -1 && errno == ETIMEDOUT);
  sleepMs (300);
  for (int i = 32; i < 40; i++) {
    CHECK (slv.readRegisters (i, &value) == 1 && value == i);
  }

  // The second half of a response is late: it is discarded before the next request
  server.split = true;
  server.delay = 700;
  CHECK (slv.readRegisters (40, &value) == -1 && errno == ETIMEDOUT);
  sleepMs (500);
  for (int i = 41; i < 50; i++) {
    CHECK (slv.readRegisters (i, &value) == 1 && value == i);
  }
  mb.close();
  return 0;
}
