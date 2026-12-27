// Functions that do not need any connection
// This test code is in the public domain.
#include <modbuspp.h>
#include "../check.h"

using namespace Modbus;

static void customRts (modbus_t *, int) {}

int main () {
  Master tcp (Tcp, "localhost", "1502");
  Master rtu (Rtu, "COM1", "19200E1");

  CHECK (tcp.isValid() && tcp.net() == Tcp);
  CHECK (rtu.isValid() && rtu.net() == Rtu);

  // Slave addresses above 247 are only allowed by a quirk
  bool refused = false;
  try {
    rtu.addSlave (250);
  }
  catch (const std::invalid_argument &) {
    refused = true;
  }
  CHECK (refused);
  CHECK (rtu.enableQuirks (QuirkMaxSlave));
  rtu.addSlave (250);
  CHECK (rtu.disableQuirks (QuirkAll));

  errno = 0;
  bool ok = rtu.rtu().setCustomRts (customRts);
#ifdef _WIN32
  CHECK (!ok && errno == ENOTSUP);
#else
  CHECK (ok);
#endif
  CHECK (!rtu.rtu().setCustomRts (nullptr));

  // CRC of the example of the Modbus specification
  const uint8_t frame[] = { 0x02, 0x07 };
  CHECK (RtuLayer::crc16 (frame, 2) == 0x4112);
  return 0;
}
