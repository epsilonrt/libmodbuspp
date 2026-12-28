// Client, router and slave in the same program: the router must forward the
// requests at the right address, and tell the client when the slave fails.
// This test code is in the public domain.
#include <chrono>
#include <string>
#include <modbuspp.h>
#include "../check.h"

using namespace Modbus;

typedef std::chrono::steady_clock Clock;

static const std::string host = "127.0.0.1";
static const std::string slavePort = "15031";
static const std::string routerPort = "15032";

int main() {
  // The real slave: 8 elements in each table
  Server device (Tcp, host, slavePort);
  BufferedSlave & real = device.addSlave (32);
  CHECK (real.setBlock (Coil, 8) == 8);
  CHECK (real.setBlock (DiscreteInput, 8) == 8);
  CHECK (real.setBlock (InputRegister, 8) == 8);
  CHECK (real.setBlock (HoldingRegister, 8) == 8);
  for (int i = 1; i <= 8; i++) {
    CHECK (real.writeRegister (i, 100 + i) == 1);
    CHECK (real.writeInputRegister (i, 200 + i) == 1);
    CHECK (real.writeCoil (i, i % 3 == 0) == 1);
    CHECK (real.writeDiscreteInput (i, i % 2 == 0) == 1);
  }
  device.setRecoveryLink (true);
  CHECK (device.open());
  CHECK (device.run());

  // The router: the tables declared for a routed slave are not used, only the
  // slave knows what it has
  Router router (Tcp, host, routerPort);
  router.setRecoveryLink (true);
  Master & line = router.addMaster ("line", Tcp, host, slavePort);
  CHECK (line.setResponseTimeout (0.3));
  router.addSlave (32, &line).setBlock (HoldingRegister, 2);
  // The same line, but the slave does not exist
  router.addSlave (33, &line);
  // A slave of the router itself
  BufferedSlave & local = router.addSlave (34);
  CHECK (local.setBlock (HoldingRegister, 2) == 2);
  CHECK (local.writeRegister (2, 3402) == 1);
  CHECK (router.open());
  CHECK (router.run());

  {
    Master mb (Tcp, host, routerPort);
    CHECK (mb.setResponseTimeout (3));
    Slave & slv = mb.addSlave (32);
    uint16_t regs[8];
    bool bits[8];
    CHECK (mb.open());

    // Reads: the first element of the request is not always the first of the table
    for (int first = 1; first <= 8; first++) {
      int nb = 9 - first;

      CHECK (slv.readRegisters (first, regs, nb) == nb);
      for (int i = 0; i < nb; i++) {
        CHECK (regs[i] == 100 + first + i);
      }
      CHECK (slv.readInputRegisters (first, regs, nb) == nb);
      for (int i = 0; i < nb; i++) {
        CHECK (regs[i] == 200 + first + i);
      }
      CHECK (slv.readCoils (first, bits, nb) == nb);
      for (int i = 0; i < nb; i++) {
        CHECK (bits[i] == ((first + i) % 3 == 0));
      }
      CHECK (slv.readDiscreteInputs (first, bits, nb) == nb);
      for (int i = 0; i < nb; i++) {
        CHECK (bits[i] == ((first + i) % 2 == 0));
      }
    }

    // Writes: checked in the slave itself, as soon as the reply is received
    const uint16_t two[] = { 1003, 1004 };
    const bool three[] = { true, true, false };

    CHECK (slv.writeRegister (6, 1006) == 1);
    CHECK (real.readRegisters (6, regs) == 1 && regs[0] == 1006);
    CHECK (slv.writeRegisters (3, two, 2) == 2);
    CHECK (real.readRegisters (1, regs, 8) == 8);
    CHECK (regs[1] == 102 && regs[2] == 1003 && regs[3] == 1004 && regs[4] == 105);
    CHECK (slv.writeCoil (5, true) == 1);
    CHECK (real.readCoils (5, bits) == 1 && bits[0]);
    CHECK (slv.writeCoils (1, three, 3) == 3);
    CHECK (real.readCoils (1, bits, 4) == 4);
    CHECK (bits[0] && bits[1] && !bits[2] && !bits[3]);

    // Refused by the slave: its own exception comes back
    CHECK (slv.readRegisters (9, regs) == -1 && errno == EMBXILADD);
    CHECK (slv.writeRegister (9, 0) == -1 && errno == EMBXILADD);
    CHECK (slv.writeRegisters (8, two, 2) == -1 && errno == EMBXILADD);
    // The other functions are routed too
    CHECK (slv.writeReadRegisters (7, two, 2, 6, regs, 3) == 3);
    CHECK (regs[0] == 1006 && regs[1] == 1003 && regs[2] == 1004);
    CHECK (real.readRegisters (7, regs, 2) == 2 && regs[0] == 1003 && regs[1] == 1004);
    uint8_t id[64];
    CHECK (slv.reportSlaveId (sizeof (id), id) > 0);
    // Not routed
    CHECK (mb.addSlave (34).readRegisters (2, regs) == 1 && regs[0] == 3402);

    // No pause between the requests
    auto start = Clock::now();
    for (int i = 0; i < 100; i++) {
      CHECK (slv.readRegisters (2, regs) == 1 && regs[0] == 102);
    }
    CHECK (Clock::now() - start < std::chrono::seconds (4));
    mb.close();
  }

  // Clients that follow each other without any pause
  for (int i = 0; i < 20; i++) {
    uint16_t value;
    Master mb (Tcp, host, routerPort);
    Slave & slv = mb.addSlave (32);

    CHECK (mb.setResponseTimeout (3));
    CHECK (mb.open());
    CHECK (slv.readRegisters (8, &value) == 1 && value == 1004);
    mb.close();
  }

  // The slave does not answer: the client is told
  {
    uint16_t value;
    Master mb (Tcp, host, routerPort);
    CHECK (mb.setResponseTimeout (3));
    Slave & nobody = mb.addSlave (33);
    Slave & slv = mb.addSlave (32);
    CHECK (mb.open());
    CHECK (nobody.readRegisters (1, &value) == -1 && errno == EMBXGTAR);
    CHECK (slv.readRegisters (2, &value) == 1 && value == 102);

    // The link to the slave is lost, then comes back
    device.close();
    CHECK (slv.readRegisters (1, &value) == -1 && errno == EMBXGPATH);
    CHECK (slv.writeRegister (1, 1) == -1 && errno == EMBXGPATH);
    CHECK (router.isRunning());
    CHECK (device.open());
    CHECK (device.run());
    CHECK (slv.readRegisters (2, &value) == 1 && value == 102);
  }
  router.close();
  CHECK (!router.isRunning());
  device.close();
  return 0;
}
