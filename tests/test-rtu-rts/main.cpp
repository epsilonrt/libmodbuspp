// Direction of a RS485 driver given by a function
// This test code is in the public domain.
#include <modbuspp.h>
#include <vector>
#include "../serial-line.h"

using namespace Modbus;

int main () {
  SerialLine line;
  Server srv (Rtu, line.port (0), "38400E1");
  Master mb (Rtu, line.port (1), "38400E1");
  std::vector<bool> levels;
  uint16_t value;

  srv.addSlave (10).setBlock (HoldingRegister, 1);
  Slave & slv = mb.addSlave (10);
  CHECK (srv.open() && srv.run());

  CHECK (mb.rtu().setCustomRts ([&levels] (bool on) { levels.push_back (on); }));
  CHECK (mb.rtu().setRts (RtsUp));
  CHECK (levels == std::vector<bool> ({ false }));

  // The driver of the port sets RTS when it is opened: the bus must be released
  levels.clear();
  CHECK (mb.open());
  CHECK (levels == std::vector<bool> ({ false }));

  levels.clear();
  CHECK (slv.readRegisters (1, &value) == 1);
  CHECK (levels == std::vector<bool> ({ true, false }));

  // Each opening
  mb.close();
  levels.clear();
  CHECK (mb.rtu().setRts (RtsDown));
  CHECK (mb.open());
  CHECK (levels == std::vector<bool> ({ true, true }));
  CHECK (slv.readRegisters (1, &value) == 1);
  CHECK (levels == std::vector<bool> ({ true, true, false, true }));
  return 0;
}
