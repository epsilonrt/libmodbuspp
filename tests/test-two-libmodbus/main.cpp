// A program linked with our static library and with the original libmodbus: each
// must use its own functions, and nothing must be defined twice.
// This test code is in the public domain.
#include <modbuspp.h>
#include "../check.h"

extern "C" int originalLocal (void);
extern "C" int originalRead (int port);

using namespace Modbus;

int main () {
  Server srv (Tcp, "127.0.0.1", "15081");

  CHECK (originalLocal() == 0);
  srv.addSlave (1).setBlock (HoldingRegister, 1);
  CHECK (srv.slave (1).writeRegister (1, 1234) == 1);
  CHECK (srv.open() && srv.run());
  {
    Master mb (Tcp, "127.0.0.1", "15081");
    Slave & slv = mb.addSlave (1);
    uint16_t value = 0;

    CHECK (mb.open());
    CHECK (slv.readRegisters (1, &value) == 1 && value == 1234);
#ifndef _WIN32
    // On Windows, the original libmodbus 3.2.0 may refuse a connection (#895)
    CHECK (originalRead (15081) == 1234);
#endif
    CHECK (slv.readRegisters (1, &value) == 1 && value == 1234);
  }
  srv.close();
  return 0;
}
