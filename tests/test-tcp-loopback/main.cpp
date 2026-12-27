// A server and a master in the same program
// This test code is in the public domain.
#include <modbuspp.h>
#include "../check.h"

using namespace Modbus;

int main () {
  const std::string port ("15020");
  Server srv (Tcp, "127.0.0.1", port);
  BufferedSlave & regs = srv.addSlave (10);
  uint16_t value = 0;

  regs.setBlock (HoldingRegister, 4);
  regs.setBlock (Coil, 4);
  CHECK (regs.writeRegister (1, 1234) == 1);
  CHECK (srv.open());
  CHECK (srv.run());

  {
    Master mb (Tcp, "127.0.0.1", port);
    Slave & slv = mb.addSlave (10);
    bool coil = false;

    CHECK (mb.open());
    CHECK (slv.readRegisters (1, &value) == 1);
    CHECK (value == 1234);
    CHECK (slv.writeRegister (2, 0xBEEF) == 1);
    CHECK (slv.readRegisters (2, &value) == 1);
    CHECK (value == 0xBEEF);
    CHECK (slv.writeCoil (3, true) == 1);
    CHECK (slv.readCoils (3, &coil) == 1);
    CHECK (coil);
    CHECK (slv.readRegisters (100, &value) == -1);

    // The server must stop even with a client still connected
    srv.close();
    CHECK (!srv.isRunning());
  }

  // ... or while it waits for a client
  Server idle (Tcp, "127.0.0.1", "15021");
  idle.addSlave (1);
  CHECK (idle.open());
  CHECK (idle.run());
  idle.close();
  CHECK (!idle.isRunning());
  return 0;
}
