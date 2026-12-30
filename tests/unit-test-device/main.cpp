// Every function of a RTU master, with two slaves at the other end of the line.
// The ports are chosen by serial-line.h
// This test code is in the public domain.
#include <modbuspp.h>
#include <vector>
#include "../serial-line.h"

using namespace Modbus;

static const char * const settings = "38400E1";

static void testSetup (Master & mb, const std::string & port) {
  CHECK (!mb.isValid());
  CHECK (mb.setBackend (Rtu, port, settings));
  CHECK (mb.isValid());
  CHECK (mb.net() == Rtu);
  CHECK (mb.connection() == port);
  CHECK (mb.settings() == settings);
  CHECK (!mb.hasSlave (33));
  mb.addSlave (10);
  mb.addSlave (33);
  CHECK (mb.hasSlave (10) && mb.hasSlave (33));
  CHECK (mb.setResponseTimeout (1.0));
  CHECK (!mb.isOpen());
  CHECK (mb.open());
  CHECK (mb.isOpen());
}

static void testRegisters (Slave & slv, uint16_t id) {
  uint16_t value = 0;

  CHECK (slv.readInputRegisters (1, &value) == 1 && value == id * 100 + 1);

  // The largest requests of the specification
  std::vector<uint16_t> in (125), out (123);
  CHECK (slv.readInputRegisters (1, in.data(), 125) == 125);
  for (int i = 0; i < 125; i++) {
    CHECK (in[i] == id * 100 + i + 1);
  }
  for (int i = 0; i < 123; i++) {
    out[i] = id * 257 + i;
  }
  CHECK (slv.writeRegisters (3, out.data(), 123) == 123);
  CHECK (slv.readRegisters (1, in.data(), 125) == 125);
  CHECK (std::vector<uint16_t> (in.begin() + 2, in.end()) == out);

  CHECK (slv.writeRegister (1, 0xBEEF) == 1);
  CHECK (slv.readRegisters (1, &value) == 1 && value == 0xBEEF);

  Data<float, EndianBigLittle> f (-3.25f), g;
  CHECK (slv.writeRegister (10, f) == 2);
  CHECK (slv.readRegister (10, g) == 2 && g.value() == -3.25f);
}

static void testBits (Slave & slv, int id) {
  bool bit = false;

  CHECK (slv.readDiscreteInputs (id == 10 ? 1 : 2, &bit) == 1 && bit);
  CHECK (slv.readDiscreteInputs (id == 10 ? 2 : 1, &bit) == 1 && !bit);

  // The largest requests of the specification
  static bool out[1968], in[2000];
  for (int i = 0; i < 1968; i++) {
    out[i] = (i * id) % 7 < 3;
  }
  CHECK (slv.writeCoils (1, out, 1968) == 1968);
  CHECK (slv.readCoils (1, in, 2000) == 2000);
  for (int i = 0; i < 1968; i++) {
    CHECK (in[i] == out[i]);
  }
  CHECK (slv.writeCoil (2000, true) == 1);
  CHECK (slv.readCoils (2000, &bit) == 1 && bit);
  CHECK (slv.writeCoil (2000, false) == 1);
  CHECK (slv.readCoils (2000, &bit) == 1 && !bit);
}

static void testErrors (Master & mb) {
  uint16_t value = 0;

  // An exception of the slave
  CHECK (mb.slave (10).readRegisters (126, &value) == -1);
  CHECK (Device::lastError() == "Illegal data address");

  // Nobody responds, then the line is still usable
  CHECK (mb.setResponseTimeout (0.2));
  mb.addSlave (40);
  CHECK (mb.slave (40).readRegisters (1, &value) == -1);
  CHECK (errno == ETIMEDOUT);
  CHECK (mb.setResponseTimeout (1.0));
  CHECK (mb.slave (10).readRegisters (1, &value) == 1 && value == 0xBEEF);
}

int main () {
  SerialLine line;
  Server srv (Rtu, line.port (0), settings);

  for (int id : { 10, 33 }) {
    BufferedSlave & s = srv.addSlave (id);
    CHECK (s.setBlock (InputRegister, 125) == 125);
    CHECK (s.setBlock (HoldingRegister, 125) == 125);
    CHECK (s.setBlock (Coil, 2000) == 2000);
    CHECK (s.setBlock (DiscreteInput, 2) == 2);
    for (int i = 0; i < 125; i++) {
      CHECK (s.writeInputRegister (i + 1, id * 100 + i + 1) == 1);
    }
    CHECK (s.writeDiscreteInput (id == 10 ? 1 : 2, true) == 1);
  }
  CHECK (srv.open());
  CHECK (srv.run());

  Master mb;
  testSetup (mb, line.port (1));
  for (int id : { 10, 33 }) {
    testRegisters (mb.slave (id), id);
    testBits (mb.slave (id), id);
  }

  SlaveReport<uint8_t> report;
  CHECK (mb.slave (33).reportSlaveId (report) > 0);
  CHECK (report.status());

  testErrors (mb);

  // The port can be closed and opened again
  mb.close();
  CHECK (!mb.isOpen());
  CHECK (mb.open());
  uint16_t value = 0;
  CHECK (mb.slave (33).readInputRegisters (1, &value) == 1 && value == 3301);
  mb.close();
  srv.close();
  CHECK (!srv.isRunning());
  return 0;
}
