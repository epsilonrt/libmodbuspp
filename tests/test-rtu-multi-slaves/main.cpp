// A RTU server with two slaves on the same serial line. It only works with our patch of libmodbus.
// This test code is in the public domain.
#include <modbuspp.h>
#include <atomic>
#include "../serial-line.h"

using namespace Modbus;

#ifndef _WIN32
static std::atomic<int> rtsOn (0), rtsOff (0);

static void customRts (modbus_t *, int on) {
  on ? rtsOn++ : rtsOff++;
}
#endif

int main () {
  SerialLine line;

  Server srv (Rtu, line.port (0), "19200E1");
  for (int id : { 10, 11 }) {
    BufferedSlave & s = srv.addSlave (id);
    s.setBlock (HoldingRegister, 2);
    CHECK (s.writeRegister (1, id * 100) == 1);
  }
  CHECK (srv.open());
  CHECK (srv.run());

  Master mb (Rtu, line.port (1), "19200E1");
  for (int id : { 10, 11 }) {
    mb.addSlave (id);
  }
  CHECK (mb.open());
  for (int id : { 10, 11, 10 }) {
    uint16_t value = 0;
    CHECK (mb.slave (id).readRegisters (1, &value) == 1);
    CHECK (value == id * 100);
  }

#ifndef _WIN32
  // The custom function drives the direction of the line, not on Windows
  CHECK (mb.rtu().setCustomRts (customRts));
  CHECK (mb.rtu().setRts (RtsUp));
  CHECK (mb.rtu().setRtsDelay (100));
  rtsOn = rtsOff = 0;
  uint16_t value = 0;
  CHECK (mb.slave (11).readRegisters (1, &value) == 1 && value == 1100);
  CHECK (rtsOn == 1 && rtsOff == 1);
#endif

  mb.close();
  srv.close();
  CHECK (!srv.isRunning());
  return 0;
}
