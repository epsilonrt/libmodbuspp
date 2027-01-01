// The reason of a failed opening
// This test code is in the public domain.
#include <modbuspp.h>
#include "../check.h"

using namespace Modbus;

static bool startsWith (const std::string & text, const std::string & begin) {
  std::cout << text << std::endl;
  return text.compare (0, begin.size(), begin) == 0 && text.size() > begin.size();
}

// Opens a master in TCP: returns errno, and checks the text
static int failure (const std::string & host, const std::string & service,
                    const std::string & name) {
  Master mb (Tcp, host, service);

  // Windows tries again for 2 seconds before a refusal
  CHECK (mb.setResponseTimeout (5));
  CHECK (mb.openError().empty());
  errno = 0;
  CHECK (!mb.open());
  const int error = errno;
  const std::string reason = Device::lastError();
  CHECK (startsWith (mb.openError(), name + ": "));
  CHECK (mb.openError() == name + ": " + reason);
  return error;
}

int main () {
  // TCP
  CHECK (failure ("127.0.0.1", "15051", "127.0.0.1:15051") == ECONNREFUSED);
  CHECK (failure ("no-such-host.invalid", "502", "no-such-host.invalid:502") == EMBUNKHOST);
  CHECK (failure ("127.0.0.1", "no-such-service", "127.0.0.1:no-such-service") == EMBUNKHOST);

  // Serial port
#ifdef _WIN32
  const std::string missing ("COM250");
#else
  const std::string missing ("/dev/no-such-port");
#endif
  Master rtu (Rtu, missing, "19200E1");
  errno = 0;
  CHECK (!rtu.open() && errno == ENOENT);
  CHECK (startsWith (rtu.openError(), missing + ": "));

  // Server
  Server srv (Tcp, "127.0.0.1", "15050");
  srv.addSlave (1).setBlock (HoldingRegister, 1);
  CHECK (srv.open() && srv.openError().empty());
  Server second (Tcp, "127.0.0.1", "15050");
  errno = 0;
  CHECK (!second.open() && errno == EADDRINUSE);
  CHECK (startsWith (second.openError(), "127.0.0.1:15050: "));

  // The port is free as soon as the server is closed, even if it had a client
  {
    Server first (Tcp, "127.0.0.1", "15055");
    first.addSlave (1).setBlock (HoldingRegister, 1);
    for (int i = 0; i < 3; i++) {
      uint16_t value;
      CHECK (first.open() && first.run());
      Master mb (Tcp, "127.0.0.1", "15055");
      CHECK (mb.open() && mb.addSlave (1).readRegisters (1, &value) == 1);
      first.close();
    }
  }

  // Router: the master that failed
  Router router (Tcp, "127.0.0.1", "15052");
  Master & good = router.addMaster ("good", Tcp, "127.0.0.1", "15050");
  Master & bad = router.addMaster ("bad", Rtu, missing, "19200E1");
  router.addSlave (1, &good);
  router.addSlave (2, &bad);
  errno = 0;
  CHECK (!router.open() && errno == ENOENT);
  CHECK (router.openError() == rtu.openError());
  CHECK (!good.isOpen());

  // A connection that is lost also has a reason
  Master client (Tcp, "127.0.0.1", "15050");
  Slave & slv = client.addSlave (1);
  uint16_t value;
  CHECK (srv.run() && client.open() && slv.readRegisters (1, &value) == 1);
  srv.close();
  errno = 0;
  CHECK (slv.readRegisters (1, &value) == -1);
  CHECK (errno == ECONNRESET || errno == EPIPE || errno == ECONNABORTED);

  // Forgotten after a success
  Master late (Tcp, "127.0.0.1", "15053");
  CHECK (late.setResponseTimeout (5));
  CHECK (!late.open() && !late.openError().empty());
  Server other (Tcp, "127.0.0.1", "15053");
  other.addSlave (1);
  CHECK (other.open());
  CHECK (late.open() && late.openError().empty());
  return 0;
}
