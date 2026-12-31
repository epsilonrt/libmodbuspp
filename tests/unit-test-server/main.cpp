// The bytes sent by a RTU server, compared with those of the Modbus Application
// Protocol Specification V1.1b3. The ports are chosen by serial-line.h
// This test code is in the public domain.
#include <modbuspp.h>
#include <iomanip>
#include <sstream>
#include <vector>
#include "../serial-line.h"

using namespace Modbus;
typedef std::vector<uint8_t> Bytes;

static const char * const settings = "38400E1";
static int unknownSlaves = 0;

static std::string hex (const uint8_t * data, int len) {
  std::ostringstream s;

  for (int i = 0; i < len; i++) {
    s << std::hex << std::setw (2) << std::setfill ('0') << (int) data[i] << ' ';
  }
  return s.str();
}

// Sends a request, compares the response. An empty response: the server is silent
static void exchange (Master & mb, const char * name, const Bytes & req, const Bytes & expected) {
  uint8_t rsp[MODBUS_MAX_ADU_LENGTH] = { 0 };

  CHECK (mb.sendRawRequest (req.data(), req.size()) == (int) req.size() + 2);
  int len = mb.receiveResponse (rsp);

  // The CRC is already checked
  const std::string got = hex (rsp, len > 2 ? len - 2 : 0);
  const std::string wanted = hex (expected.data(), expected.size());

  if (got != wanted) {
    std::cerr << name << ": got " << got << "instead of " << wanted << std::endl;
    std::exit (EXIT_FAILURE);
  }
  std::cout << "ok " << name << std::endl;
}

// Called for the slaves that the server does not know
static int onMessage (Message * req, Device * dev) {
  if (req->slave() == 50 && req->function() == ReadHoldingRegisters) {
    Response rsp (*req);

    unknownSlaves++;
    rsp.setSize (1);
    rsp.setByteCount (2);
    rsp.setRegisterValue (0, 0x1234);
    return dev->sendRawMessage (rsp, true);
  }
  return 0;
}

int main () {
  SerialLine line;
  Server srv (Rtu, line.port (0), settings);
  BufferedSlave & slv = srv.addSlave (17);

  CHECK (slv.setBlock (Coil, 40) == 40);
  CHECK (slv.setBlock (DiscreteInput, 40) == 40);
  CHECK (slv.setBlock (InputRegister, 10) == 10);
  CHECK (slv.setBlock (HoldingRegister, 125) == 125);
  srv.setMessageCallback (onMessage);
  CHECK (srv.open());
  CHECK (srv.run());
  CHECK (srv.isRunning());

  Master mb (Rtu, line.port (1), settings);
  mb.addSlave (17);
  CHECK (mb.setResponseTimeout (1.0));
  CHECK (mb.open());

  // Values of the program, read by the master
  CHECK (slv.writeInputRegister (9, 0x000A) == 1);
  CHECK (slv.writeDiscreteInput (1, true) == 1);
  CHECK (slv.writeDiscreteInput (10, true) == 1);

  exchange (mb, "01 read coils", { 17, 1, 0, 0, 0, 10 }, { 17, 1, 2, 0, 0 });
  exchange (mb, "02 read discrete inputs", { 17, 2, 0, 0, 0, 10 }, { 17, 2, 2, 0x01, 0x02 });
  exchange (mb, "04 read input registers", { 17, 4, 0, 8, 0, 1 }, { 17, 4, 2, 0x00, 0x0A });
  exchange (mb, "05 write a coil", { 17, 5, 0, 2, 0xFF, 0 }, { 17, 5, 0, 2, 0xFF, 0 });
  exchange (mb, "06 write a register", { 17, 6, 0, 1, 0, 3 }, { 17, 6, 0, 1, 0, 3 });
  exchange (mb, "0F write coils", { 17, 15, 0, 19, 0, 10, 2, 0xCD, 0x01 }, { 17, 15, 0, 19, 0, 10 });
  exchange (mb, "01 read them again", { 17, 1, 0, 19, 0, 10 }, { 17, 1, 2, 0xCD, 0x01 });
  exchange (mb, "10 write registers", { 17, 16, 0, 2, 0, 2, 4, 0, 10, 1, 2 }, { 17, 16, 0, 2, 0, 2 });
  exchange (mb, "03 read them again", { 17, 3, 0, 1, 0, 3 }, { 17, 3, 6, 0, 3, 0, 10, 1, 2 });
  exchange (mb, "16 mask a register", { 17, 22, 0, 2, 0, 0xF2, 0, 0x25 }, { 17, 22, 0, 2, 0, 0xF2, 0, 0x25 });
  // (0x000A AND 0xF2) OR (0x25 AND NOT 0xF2) = 0x0007
  exchange (mb, "17 write, then read", { 17, 23, 0, 2, 0, 2, 0, 20, 0, 1, 2, 0xAB, 0xCD },
            { 17, 23, 4, 0, 0x07, 1, 2 });

  // Values of the master, read by the program
  uint16_t value = 0;
  bool bit = false;
  CHECK (slv.readRegisters (21, &value) == 1 && value == 0xABCD);
  CHECK (slv.readCoils (3, &bit) == 1 && bit);

  // Not with an unknown code: libmodbus cannot find the end of such a request in RTU
  exchange (mb, "exception 1, function", { 17, 7 }, { 17, 0x87, 1 });
  exchange (mb, "exception 2, address", { 17, 3, 0, 124, 0, 2 }, { 17, 0x83, 2 });
  exchange (mb, "exception 3, no register", { 17, 3, 0, 0, 0, 0 }, { 17, 0x83, 3 });
  exchange (mb, "exception 3, 126 registers", { 17, 3, 0, 0, 0, 126 }, { 17, 0x83, 3 });

  CHECK (mb.setResponseTimeout (0.2));
  exchange (mb, "silent for another slave", { 18, 3, 0, 0, 0, 1 }, {});
  exchange (mb, "silent for a broadcast", { 0, 6, 0, 30, 0x43, 0x21 }, {});
  CHECK (mb.setResponseTimeout (1.0));
  exchange (mb, "the broadcast is executed", { 17, 3, 0, 30, 0, 1 }, { 17, 3, 2, 0x43, 0x21 });

  // The program can respond for other slaves
  exchange (mb, "callback", { 50, 3, 0, 0, 0, 1 }, { 50, 3, 2, 0x12, 0x34 });
  CHECK (unknownSlaves == 1);

  // The server can be stopped, then started again
  srv.close();
  CHECK (!srv.isRunning() && !srv.isOpen());
  CHECK (srv.open());
  CHECK (srv.run());
  exchange (mb, "after a restart", { 17, 3, 0, 1, 0, 1 }, { 17, 3, 2, 0, 3 });

  mb.close();
  srv.close();
  CHECK (!srv.isRunning());
  return 0;
}
