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

  // The router: it declares 10 holding registers, 2 more than the slave has
  Router router (Tcp, host, routerPort);
  router.setRecoveryLink (true);
  Master & line = router.addMaster ("line", Tcp, host, slavePort);
  CHECK (line.setResponseTimeout (0.3));
  BufferedSlave & routed = router.addSlave (32, &line);
  routed.setBlock (Coil, 8);
  routed.setBlock (DiscreteInput, 8);
  routed.setBlock (InputRegister, 8);
  routed.setBlock (HoldingRegister, 10);
  // The same line, but no coil at all
  router.addSlave (33, &line).setBlock (HoldingRegister, 8);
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

    // Outside of the tables of the router
    CHECK (slv.readRegisters (11, regs) == -1 && errno == EMBXILADD);
    CHECK (slv.writeRegister (11, 0) == -1 && errno == EMBXILADD);
    CHECK (mb.addSlave (33).readCoils (1, bits) == -1 && errno == EMBXILADD);
    // Refused by the slave
    CHECK (slv.readRegisters (9, regs) == -1 && errno == EMBXILADD);
    CHECK (slv.writeRegister (9, 0) == -1 && errno == EMBXILADD);
    CHECK (slv.writeRegisters (9, two, 2) == -1 && errno == EMBXILADD);
    // Not forwarded by the router: it must not claim that it is done
    CHECK (slv.writeReadRegisters (1, two, 2, 1, regs, 2) == -1 && errno == EMBXILFUN);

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
    CHECK (slv.readRegisters (8, &value) == 1 && value == 108);
    mb.close();
  }

  // The slave disappears: the client must be told, and the router must survive
  device.close();
  {
    uint16_t value;
    uint8_t id[64];
    Master mb (Tcp, host, routerPort);
    Slave & slv = mb.addSlave (32);

    CHECK (mb.setResponseTimeout (3));
    CHECK (mb.open());
    CHECK (slv.readRegisters (1, &value) == -1 && errno == EMBXGTAR);
    CHECK (slv.writeRegister (1, 1) == -1 && errno == EMBXGTAR);
    CHECK (slv.reportSlaveId (sizeof (id), id) == -1 && errno == EMBXGTAR);
    CHECK (router.isRunning());
  }
  router.close();
  CHECK (!router.isRunning());
  return 0;
}
