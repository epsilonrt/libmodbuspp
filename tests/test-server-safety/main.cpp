// What a client or a callback does must not stop the server, nor make the other
// clients wait.
// This test code is in the public domain.
#include <modbuspp.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
# include <winsock2.h>
typedef SOCKET Socket;
static void closeSocket (Socket s) { closesocket (s); }
#else
# include <arpa/inet.h>
# include <fcntl.h>
# include <netinet/in.h>
# include <netinet/tcp.h>
# include <signal.h>
# include <sys/resource.h>
# include <sys/select.h>
# include <sys/socket.h>
# include <unistd.h>
typedef int Socket;
static void closeSocket (Socket s) { close (s); }
#endif
#include "../check.h"

using namespace Modbus;
typedef std::vector<uint8_t> Bytes;
typedef std::chrono::steady_clock Clock;

static const std::string host = "127.0.0.1";
static const int port = 15071;

static double since (Clock::time_point t) {
  return std::chrono::duration<double> (Clock::now() - t).count();
}

static void ms (int t) {
  std::this_thread::sleep_for (std::chrono::milliseconds (t));
}

class Client {
  public:
    Client () : s (socket (AF_INET, SOCK_STREAM, 0)) {
      struct sockaddr_in a = sockaddr_in();
      int one = 1;

      a.sin_family = AF_INET;
      a.sin_port = htons (port);
      a.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
      CHECK (connect (s, reinterpret_cast<struct sockaddr *> (&a), sizeof (a)) == 0);
      setsockopt (s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char *> (&one), sizeof (one));
    }
    ~Client () {
      closeSocket (s);
    }
    bool send (const Bytes & b) {
      return ::send (s, reinterpret_cast<const char *> (b.data()), static_cast<int> (b.size()), 0) ==
             static_cast<int> (b.size());
    }
    // Empty after timeout ms, or if the server has closed the connection
    Bytes receive (int timeout = 2000) {
      Bytes b (300);
      fd_set set;
      struct timeval tv = { timeout / 1000, (timeout % 1000) * 1000 };

      FD_ZERO (&set);
      FD_SET (s, &set);
      if (select (static_cast<int> (s) + 1, &set, NULL, NULL, &tv) != 1) {
        return Bytes();
      }
      const int n = static_cast<int> (recv (s, reinterpret_cast<char *> (b.data()), 300, 0));
      b.resize (n > 0 ? n : 0);
      return b;
    }
  private:
    Client (const Client &);
    Socket s;
};

// Reads the holding register addr
static Bytes request (uint8_t tid, uint8_t addr) {
  return { 0, tid, 0, 0, 0, 6, 10, 3, 0, addr, 0, 1 };
}
static Bytes response (uint8_t tid, uint8_t value) {
  return { 0, tid, 0, 0, 0, 5, 10, 3, 2, 0, value };
}

struct TestServer : public Server {
  TestServer () : Server (Tcp, host, std::to_string (port)) {
    CHECK (addSlave (10).setBlock (HoldingRegister, 100) == 100);
    for (int i = 0; i < 100; i++) {
      CHECK (slave (10).writeRegister (i + 1, 100 + i) == 1);
    }
  }
  ~TestServer () {
    terminate(); // before the end of this part of the object
  }
  void start () {
    CHECK (open() && run());
  }
};

static void clients () {
  TestServer srv;
  srv.start();
  Client good;

  // A client that sends its request byte by byte: the others do not wait
  {
    Client slow;
    const Bytes r = request (1, 5);
    double longest = 0;

    for (size_t i = 0; i < r.size(); i++) {
      CHECK (slow.send (Bytes (1, r[i])));
      ms (60);
      if (i + 1 < r.size()) {
        const auto start = Clock::now();
        CHECK (good.send (request (2, 6)) && good.receive() == response (2, 106));
        longest = (std::max) (longest, since (start));
      }
    }
    CHECK (slow.receive() == response (1, 105));
    std::cout << "with a slow client: " << longest << " s" << std::endl;
    CHECK (longest < 0.3);
  }

  // A client that never ends its request is dropped after the byte timeout
  {
    Client half;
    CHECK (half.send ({ 0, 1, 0, 0 }));
    ms (300);
    const auto start = Clock::now();
    CHECK (half.receive (3000).empty() && since (start) < 2);
  }

  // Unknown functions, wrong quantities: refused, without a pause for the others
  {
    Client bad;
    const Bytes requests[] = {
      { 0, 1, 0, 0, 0, 2, 10, 0x63 }, { 0, 1, 0, 0, 0, 5, 10, 0x2B, 14, 1, 0 },
      { 0, 1, 0, 0, 0, 6, 10, 3, 0, 0, 0xFF, 0xFF }
    };
    for (const Bytes & r : requests) {
      const auto start = Clock::now();
      CHECK (bad.send (r) && good.send (request (3, 7)));
      CHECK (good.receive() == response (3, 107));
      const Bytes e = bad.receive();
      CHECK (since (start) < 0.3);
      CHECK (e.size() == 9 && e[7] == (r[7] | 0x80) && e[8] == (r[7] == 3 ? 3 : 1));
      // and the next request of this client is understood
      CHECK (bad.send (request (4, 8)) && bad.receive() == response (4, 108));
    }
    // Too many bytes for this function, according to the header
    CHECK (bad.send ({ 0, 5, 0, 0, 0, 8, 10, 3, 0, 9, 0, 1, 0xAA, 0xBB }));
    CHECK (bad.receive() == response (5, 109));
    CHECK (bad.send (request (6, 10)) && bad.receive() == response (6, 110));
    // Not enough bytes, or a senseless length: libmodbus has always ignored it
    for (uint8_t length : { 0, 1, 5 }) {
      CHECK (bad.send ({ 0, 6, 0, 0, 0, length, 10, 3, 0, 9, 0, 1 }));
      CHECK (bad.receive() == response (6, 109));
    }
    CHECK (bad.send ({ 0, 6, 0, 0, 2, 6, 10, 3, 0, 9, 0, 1 }) && bad.receive() == response (6, 109));
    // Two requests in the same block
    Bytes two = request (7, 11);
    const Bytes second = request (8, 12);
    two.insert (two.end(), second.begin(), second.end());
    CHECK (bad.send (two));
    Bytes both = bad.receive();
    while (both.size() < 22) {
      const Bytes more = bad.receive();
      CHECK (! more.empty());
      both.insert (both.end(), more.begin(), more.end());
    }
    CHECK (both[10] == 111 && both[21] == 112);
  }

  // Incomplete requests, or too long: this client is dropped
  for (const Bytes & r : { Bytes ({ 0, 1, 0, 0, 0, 3, 10, 3, 0 }), Bytes ({ 0, 1, 0, 0, 0, 1, 10 }),
                           Bytes ({ 0, 1, 0, 0, 2, 0, 10, 3 }),
                           Bytes ({ 0, 1, 0, 0, 0, 15, 10, 23, 0, 0, 0, 1, 0, 0, 0, 1, 255, 0, 0 }),
                           Bytes ({ 0, 1, 0, 0, 0, 8, 10, 16, 0, 0, 0, 1, 200, 0 }) }) {
    Client bad;
    CHECK (bad.send (r) && bad.receive (1500).empty());
    CHECK (good.send (request (9, 1)) && good.receive() == response (9, 101));
  }
}

static void callbacks () {
  static std::atomic<int> calls (0);

  // An exception: this request fails, the server goes on
  {
    TestServer srv;
    srv.slave (10).setBeforeReplyCallback ([] (Message * req, Device *) -> int {
      if (req->startingAddress() == 1) throw std::runtime_error ("test");
      if (req->startingAddress() == 2) throw 3;
      return 0;
    });
    srv.slave (10).setAfterReplyCallback ([] (Message * req, Device *) -> int {
      if (req->startingAddress() == 3) throw std::runtime_error ("test");
      return 0;
    });
    srv.start();
    Client c;
    for (uint8_t addr : { 1, 2 }) {
      CHECK (c.send (request (1, addr)));
      CHECK (c.receive() == Bytes ({ 0, 1, 0, 0, 0, 3, 10, 0x83, 4 }));
    }
    for (uint8_t addr : { 3, 4 }) {
      CHECK (c.send (request (1, addr)) && c.receive() == response (1, 100 + addr));
    }
    CHECK (srv.isRunning());
  }

  // terminate() then close() in a callback, and the same server starts again
  {
    TestServer srv;
    srv.slave (10).setAfterReplyCallback ([] (Message * req, Device * dev) -> int {
      Server * s = static_cast<Server *> (dev);
      calls++;
      if (req->startingAddress() == 1) s->terminate();
      if (req->startingAddress() == 2) s->close();
      return 0;
    });
    for (int i = 0; i < 6; i++) {
      const uint8_t addr = 1 + i % 2;

      srv.start();
      {
        Client c;
        CHECK (c.send (request (1, addr)) && c.receive() == response (1, 100 + addr));
      }
      if (i < 4) {
        const auto start = Clock::now();
        while (srv.isRunning()) {
          CHECK (since (start) < 3);
          ms (1);
        }
        CHECK (srv.isOpen() == (addr == 1));
      }
      if (addr == 1) {
        if (i == 0) {
          CHECK (srv.run()); // still open
          Client c;
          CHECK (c.send (request (1, 5)) && c.receive() == response (1, 105));
        }
        srv.close();
      }
      // else open() immediately, while the thread may still be there
    }
    CHECK (calls == 7);
  }

  // close() before the response
  {
    TestServer srv;
    srv.slave (10).setBeforeReplyCallback ([] (Message *, Device * dev) -> int {
      static_cast<Server *> (dev)->close();
      return 0;
    });
    srv.start();
    Client c;
    CHECK (c.send (request (1, 1)) && c.receive().empty());
  }

  // With poll(), the exception is for the program that called it
  {
    TestServer srv;
    srv.slave (10).setBeforeReplyCallback ([] (Message *, Device *) -> int {
      throw std::runtime_error ("test");
    });
    CHECK (srv.open());
    bool caught = false;
    std::thread t ([] { Client c; c.send (request (1, 1)); c.receive(); });
    for (int i = 0; i < 100 && ! caught; i++) {
      try {
        srv.poll (100);
      }
      catch (const std::runtime_error &) {
        caught = true;
      }
    }
    t.join();
    CHECK (caught);
  }
}

static void configurations () {
  // No backend yet
  bool caught = false;
  try {
    Server().addSlave (10);
  }
  catch (const std::runtime_error &) {
    caught = true;
  }
  CHECK (caught);

  // The slaves of a replaced master use the new one
  Router router (Tcp, host, std::to_string (port));
  router.addSlave (10, & router.addMaster ("line", Tcp, host, "1"));
  Master & m = router.addMaster ("line", Tcp, host, "2");
  CHECK (router.slave (10).device() == &m);
}

#ifndef _WIN32
// select() cannot use the descriptors above FD_SETSIZE
static void descriptors () {
  struct rlimit limit;

  CHECK (getrlimit (RLIMIT_NOFILE, &limit) == 0);
  limit.rlim_cur = FD_SETSIZE + 200;
  if (setrlimit (RLIMIT_NOFILE, &limit) != 0) {
    std::cout << "not enough descriptors, not tested" << std::endl;
    return;
  }

  TestServer low, high;
  std::vector<int> fds;
  low.start();
  for (int fd = open ("/dev/null", O_RDONLY); fd >= 0 && fd < FD_SETSIZE + 50; fd = dup (fd)) {
    fds.push_back (fd);
  }
  CHECK (fds.back() >= FD_SETSIZE);
  high.close();
  errno = 0;
  Server other (Tcp, host, "15072");
  CHECK (! other.open() && errno == EMFILE);
  {
    // The server refuses this client, and goes on. The descriptor of the client
    // itself is also too high for receive()
    Client refused;
    ms (200);
  }
  for (int fd : fds) {
    close (fd);
  }
  Client c;
  CHECK (c.send (request (1, 1)) && c.receive() == response (1, 101));
  CHECK (other.open());
}
#endif

int main () {
#ifdef _WIN32
  WSADATA w;
  CHECK (WSAStartup (0x202, &w) == 0);
#else
  signal (SIGPIPE, SIG_IGN);
#endif
  clients();
  callbacks();
  configurations();
#ifndef _WIN32
  descriptors();
#endif
  return 0;
}
