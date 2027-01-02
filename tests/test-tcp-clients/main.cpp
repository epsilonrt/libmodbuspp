// Several TCP clients connected at the same time to a server, then to a router.
// This test code is in the public domain.
#include <modbuspp.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
# include <winsock2.h>
# include <ws2tcpip.h>
typedef SOCKET Socket;
static void closeSocket (Socket s) { closesocket (s); }
#else
# include <arpa/inet.h>
# include <netinet/in.h>
# include <netinet/tcp.h>
# include <signal.h>
# include <sys/select.h>
# include <sys/socket.h>
# include <unistd.h>
typedef int Socket;
static void closeSocket (Socket s) { close (s); }
#endif
#include "../check.h"

using namespace Modbus;
typedef std::chrono::steady_clock Clock;

static const std::string host = "127.0.0.1";

static double since (Clock::time_point t) {
  return std::chrono::duration<double> (Clock::now() - t).count();
}

static void sleepMs (int ms) {
  std::this_thread::sleep_for (std::chrono::milliseconds (ms));
}

static struct sockaddr_in address (int port) {
  struct sockaddr_in a = sockaddr_in();

  a.sin_family = AF_INET;
  a.sin_port = htons (static_cast<uint16_t> (port));
  a.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  return a;
}

static bool readable (Socket s, int ms) {
  fd_set set;
  struct timeval tv = { ms / 1000, (ms % 1000) * 1000 };

  FD_ZERO (&set);
  FD_SET (s, &set);
  return select (static_cast<int> (s) + 1, &set, NULL, NULL, &tv) > 0;
}

// A client which does not follow the rules
class RawClient {
  public:
    explicit RawClient (int port) : s (socket (AF_INET, SOCK_STREAM, 0)) {
      struct sockaddr_in a = address (port);

      CHECK (connect (s, reinterpret_cast<struct sockaddr *> (&a), sizeof (a)) == 0);
    }
    ~RawClient () {
      closeSocket (s);
    }
    // Cuts the connection instead of closing it properly
    void reset () {
      struct linger l = { 1, 0 };

      setsockopt (s, SOL_SOCKET, SO_LINGER, reinterpret_cast<const char *> (&l), sizeof (l));
    }
    bool write (const std::vector<uint8_t> & data) {
      return send (s, reinterpret_cast<const char *> (data.data()),
                   static_cast<int> (data.size()), 0) == static_cast<int> (data.size());
    }
    bool writable () {
      fd_set set;
      struct timeval tv = { 0, 0 };

      FD_ZERO (&set);
      FD_SET (s, &set);
      return select (static_cast<int> (s) + 1, NULL, &set, NULL, &tv) > 0;
    }
    Socket s;
};

// Reads nb registers from the first one
static std::vector<uint8_t> request (uint8_t slave, uint8_t nb) {
  return { 0, 1, 0, 0, 0, 6, slave, 3, 0, 0, 0, nb };
}

// A master with its own connection
struct Client {
  explicit Client (int port, int id = 10) :
    mb (Tcp, host, std::to_string (port)), slave (mb.addSlave (id)) {
    CHECK (mb.setResponseTimeout (3));
    CHECK (mb.open());
  }
  bool ok (int reg) {
    uint16_t value = 0;

    return slave.readRegisters (reg, &value) == 1 && value == 100 + reg;
  }
  Master mb;
  Slave & slave;
};

static void addRegisters (Server & srv) {
  BufferedSlave & slave = srv.addSlave (10);

  CHECK (slave.setBlock (HoldingRegister, 120) == 120);
  for (int i = 1; i <= 120; i++) {
    CHECK (slave.writeRegister (i, 100 + i) == 1);
  }
}

// ----------------------------------------------------------------------------
static void testServer (int port, bool recovery) {
  Server srv (Tcp, host, std::to_string (port));
  addRegisters (srv);
  srv.setRecoveryLink (recovery);
  CHECK (srv.maxClients() == 8);
  CHECK (srv.open());
  CHECK (srv.run());

  Client a (port), b (port), c (port);
  for (int i = 1; i <= 50; i++) {
    CHECK (a.ok (i) && b.ok (i + 1) && c.ok (i + 2));
  }

  // A talkative client does not prevent the others from being served
  std::atomic<bool> stop (false);
  std::atomic<int> count (0);
  std::thread talkative ([&] {
    while (!stop) {
      CHECK (c.ok (1 + count % 100));
      count++;
    }
  });
  for (int i = 1; i <= 20; i++) {
    auto start = Clock::now();

    CHECK (a.ok (i) && b.ok (i));
    CHECK (since (start) < 0.5);
    sleepMs (5);
  }
  stop = true;
  talkative.join();
  CHECK (count > 20);

  // Clients which leave, properly or not
  for (int i = 1; i <= 10; i++) {
    {
      Client leaving (port);
      CHECK (leaving.ok (i));
      leaving.mb.close();
    }
    {
      RawClient cut (port);
      CHECK (cut.write (request (10, 1)));
      cut.reset();
    }
    CHECK (a.ok (i) && b.ok (i));
  }
  {
    // The beginning of a request, then nothing: the others wait for the byte
    // timeout at most
    RawClient partial (port);
    CHECK (partial.write ({ 0, 1, 0 }));
    sleepMs (100);
    auto start = Clock::now();
    CHECK (a.ok (7) && b.ok (8));
    CHECK (since (start) < 1.5);
    CHECK (readable (partial.s, 1000)); // closed by the server
  }
  {
    // Never reads its responses: closed by the server once the buffers are
    // full, without blocking the others
    RawClient deaf (port);
    std::vector<uint8_t> many;
    for (int i = 0; i < 50; i++) {
      const std::vector<uint8_t> one = request (10, 120);
      many.insert (many.end(), one.begin(), one.end());
    }
    auto start = Clock::now();
    auto last = start;
    bool closed = false;
    while (!closed && since (start) < 20) {
      if (!deaf.writable()) {
        sleepMs (1);
      }
      else {
        closed = !deaf.write (many);
      }
      if (since (last) > 0.02) {
        last = Clock::now();
        CHECK (a.ok (9));
        CHECK (since (last) < 0.5);
      }
    }
    CHECK (closed);
    CHECK (b.ok (10));
  }

  // Stops at once with several clients
  CHECK (srv.isConnected());
  auto start = Clock::now();
  srv.close();
  CHECK (since (start) < 1);
  CHECK (!srv.isConnected());

  // ... and starts again
  CHECK (srv.open());
  CHECK (srv.run());
  Client d (port), e (port);
  CHECK (d.ok (1) && e.ok (2) && d.ok (3));
  srv.close();
}

// ----------------------------------------------------------------------------
// "*" is all the addresses: on Windows, only IPv6 clients were accepted
static void testAllAddresses (int port) {
  Server srv (Tcp, "*", std::to_string (port));
  addRegisters (srv);
  CHECK (srv.open());
  CHECK (srv.run());

  Client a (port); // 127.0.0.1
  CHECK (a.ok (1) && a.ok (2));
  srv.close();
}

// ----------------------------------------------------------------------------
// The first client always has other requests waiting: each one still has its turn
static void testTurns (int port) {
  Server srv (Tcp, host, std::to_string (port));
  addRegisters (srv);
  srv.setRecoveryLink (true);
  CHECK (srv.open());
  CHECK (srv.run());

  RawClient greedy (port);
  int on = 1;
  setsockopt (greedy.s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char *> (&on), sizeof (on));
  std::atomic<bool> stop (false);
  std::atomic<long> served (0);
  std::thread thread ([&] {
    const std::vector<uint8_t> one = request (10, 1);
    long sent = 0, received = 0;

    while (!stop) {
      while (sent - received / 11 < 1000) { // a response has 11 bytes
        CHECK (greedy.write (one));
        sent++;
      }
      char buffer[1024];
      int n = static_cast<int> (recv (greedy.s, buffer, sizeof (buffer), 0));
      CHECK (n > 0);
      received += n;
      served = received / 11;
    }
  });
  while (served < 1000) {
    sleepMs (1);
  }
  Client a (port), b (port);
  for (int i = 1; i <= 50; i++) {
    auto start = Clock::now();

    CHECK (a.ok (i) && b.ok (i));
    CHECK (since (start) < 0.5);
  }
  stop = true;
  thread.join();
  srv.close();
}

// ----------------------------------------------------------------------------
static void testLimit (int port) {
  Server srv (Tcp, host, std::to_string (port));
  addRegisters (srv);
  srv.setRecoveryLink (true);

  int refused = 0;
  for (int max : { 0, -1, 61 }) {
    try {
      srv.setMaxClients (max);
    }
    catch (const std::invalid_argument &) {
      refused++;
    }
  }
  CHECK (refused == 3 && srv.maxClients() == 8);
  srv.setMaxClients (3);
  CHECK (srv.maxClients() == 3);
  CHECK (srv.open());
  try {
    srv.setMaxClients (4);
  }
  catch (const std::logic_error &) {
    refused++;
  }
  CHECK (refused == 4 && srv.maxClients() == 3);
  CHECK (srv.run());

  Client a (port), b (port), c (port);
  CHECK (a.ok (1));
  sleepMs (20);
  CHECK (b.ok (1));
  sleepMs (20);
  CHECK (c.ok (1));
  sleepMs (20);
  CHECK (a.ok (2));
  sleepMs (20);
  // b is now the one that has been silent for the longest time
  Client d (port);
  CHECK (d.ok (3));
  CHECK (a.ok (4) && c.ok (4) && d.ok (4));
  CHECK (!b.ok (5));
  srv.close();
}

// ----------------------------------------------------------------------------
// The server is polled by the program itself
static void testPoll (int port, bool recovery) {
  Server srv (Tcp, host, std::to_string (port));
  addRegisters (srv);
  srv.setRecoveryLink (recovery);
  CHECK (srv.open());

  std::atomic<bool> done (false);
  int errors = 0;
  std::thread clients ([&] {
    Client a (port), b (port);
    for (int i = 1; i <= 20; i++) {
      CHECK (a.ok (i) && b.ok (i + 1));
    }
    b.mb.close();
    for (int i = 1; i <= 20; i++) {
      CHECK (a.ok (i));
    }
    done = true;
    sleepMs (200);
  });
  while (!done) {
    if (srv.poll (20) < 0) {
      errors++;
    }
  }
  // Without recovery-link, the program is told that a client has left
  CHECK (errors == (recovery ? 0 : 1));
  auto start = Clock::now();
  srv.close();
  CHECK (since (start) < 1);
  clients.join();
}

// ----------------------------------------------------------------------------
// The slave behind the router: 32 answers after 5 ms, 31 never does. Another
// request must never come before the end of the current one.
class SlowSlave {
  public:
    explicit SlowSlave (int port) : listening (socket (AF_INET, SOCK_STREAM, 0)),
      stop (false), overlap (false), requests (0) {
      struct sockaddr_in a = address (port);
      int on = 1;

      setsockopt (listening, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char *> (&on), sizeof (on));
      CHECK (bind (listening, reinterpret_cast<struct sockaddr *> (&a), sizeof (a)) == 0);
      CHECK (listen (listening, 5) == 0);
      thread = std::thread (&SlowSlave::run, this);
    }
    ~SlowSlave () {
      stop = true;
      thread.join();
      closeSocket (listening);
    }

  private:
    void run () {
      while (!stop) {
        if (readable (listening, 20)) {
          Socket s = accept (listening, NULL, NULL);

          while (!stop && serve (s)) {}
          closeSocket (s);
        }
      }
    }
    bool serve (Socket s) {
      uint8_t req[12];
      int len = 0;

      if (!readable (s, 20)) {
        return true;
      }
      while (len < 12) {
        int n = static_cast<int> (recv (s, reinterpret_cast<char *> (req) + len, 12 - len, 0));

        if (n <= 0) {
          return false;
        }
        len += n;
      }
      requests++;
      overlap = overlap || readable (s, 5);
      if (req[6] == 32) {
        const int value = 100 + req[9] + 1;
        const uint8_t rsp[] = { req[0], req[1], 0, 0, 0, 5, req[6], req[7], 2, 0, static_cast<uint8_t> (value) };

        CHECK (send (s, reinterpret_cast<const char *> (rsp), sizeof (rsp), 0) == sizeof (rsp));
      }
      return true;
    }
    Socket listening;
    std::atomic<bool> stop;
    std::thread thread;

  public:
    std::atomic<bool> overlap;
    std::atomic<int> requests;
};

static void testRouter (int port, int slavePort) {
  Router router (Tcp, host, std::to_string (port)); // starts the sockets on Windows
  Master & line = router.addMaster ("line", Tcp, host, std::to_string (slavePort));
  Server starter (Tcp, host, std::to_string (slavePort + 1));
  CHECK (starter.open());
  starter.close();

  SlowSlave slow (slavePort);
  router.setRecoveryLink (true);
  CHECK (line.setResponseTimeout (0.2));
  router.addSlave (32, &line);
  router.addSlave (31, &line);
  CHECK (router.open());
  CHECK (router.run());

  std::vector<std::thread> threads;
  for (int n = 0; n < 4; n++) {
    threads.emplace_back ([port, n] {
      Client client (port, 32);

      for (int i = 0; i < 25; i++) {
        CHECK (client.ok (1 + n * 25 + i)); // its own response, not that of another
      }
    });
  }
  threads.emplace_back ([port] {
    Client client (port, 31);
    uint16_t value;

    for (int i = 0; i < 3; i++) {
      CHECK (client.slave.readRegisters (1, &value) == -1 && errno == EMBXGTAR);
    }
  });
  for (auto & t : threads) {
    t.join();
  }
  CHECK (slow.requests == 103);
  CHECK (!slow.overlap);
  router.close();
}

// ----------------------------------------------------------------------------
static void testJson () {
  const char * const name = "test-tcp-clients.json";
  {
    std::ofstream file (name);
    file << "{ \"server\": { \"mode\": \"tcp\", \"connection\": \"127.0.0.1\", \"settings\": \"15068\","
         " \"max-clients\": 3, \"slaves\": [ { \"id\": 10 } ] },"
         " \"router\": { \"mode\": \"tcp\", \"connection\": \"127.0.0.1\", \"settings\": \"15069\","
         " \"max-clients\": 20, \"masters\": [] } }";
    CHECK (file.good());
  }
  CHECK (Server (name, "server").maxClients() == 3);
  CHECK (Router (name, "router").maxClients() == 20);
  std::remove (name);
}

int main () {
#ifndef _WIN32
  signal (SIGPIPE, SIG_IGN); // for the sockets of the test itself
#endif
  testServer (15061, true);
  testServer (15062, false);
  testAllAddresses (15074);
  testTurns (15070);
  testLimit (15063);
  testPoll (15064, true);
  testPoll (15065, false);
  testRouter (15066, 15067);
  testJson();
  return 0;
}
