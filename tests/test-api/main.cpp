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

  // With the data of the user. setRts() calls the function.
  std::vector<bool> levels;
  ok = rtu.rtu().setCustomRts ([&levels] (bool on) { levels.push_back (on); });
#ifdef _WIN32
  CHECK (!ok && errno == ENOTSUP);
#else
  CHECK (ok && rtu.rtu().setRts (RtsUp) && rtu.rtu().setRts (RtsDown));
  CHECK (levels == std::vector<bool> ({ false, true }));
  // Its exceptions do not go through libmodbus
  CHECK (rtu.rtu().setCustomRts ([] (bool) { throw std::runtime_error ("rts"); }));
  CHECK (rtu.rtu().setRts (RtsUp));
#endif
  CHECK (!rtu.rtu().setCustomRts (std::function<void (bool)>()));

  // CRC of the example of the Modbus specification
  const uint8_t frame[] = { 0x02, 0x07 };
  CHECK (RtuLayer::crc16 (frame, 2) == 0x4112);

  // The reason of a failure is known on every system
#ifdef _WIN32
  Master missing (Rtu, "COM250", "19200E1");
#else
  Master missing (Rtu, "/dev/no-such-port", "19200E1");
#endif
  errno = 0;
  CHECK (!missing.open() && errno == ENOENT);
  return 0;
}
