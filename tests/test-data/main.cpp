// Messages, slave reports, blocks and text conversions: nothing must be read or
// written out of the buffers, and nothing refused must be accepted silently.
// This test code is in the public domain.
#include <modbuspp.h>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
#include "../check.h"

using namespace Modbus;
typedef std::vector<uint8_t> Bytes;

template <typename E, typename F>
static bool throws (F f) {
  try {
    f();
  }
  catch (const E &) {
    return true;
  }
  return false;
}

static void messages () {
  // The buffer of a message made from a few bytes can be completed
  Request req (Rtu, Bytes ({ 10, 3 }));
  Request copy (req);
  for (Request * r : { &req, &copy }) {
    r->setStartingAdress (0x1234);
    r->setQuantity (2);
    CHECK (r->startingAddress() == 0x1234 && r->quantity() == 2 && r->aduSize() == 6);
  }
  Response rsp (req);
  rsp.setRegisterValue (120, 0x55AA);
  CHECK (rsp.registerValue (120) == 0x55AA);

  // Too long
  const Bytes big (400, 0xAA);
  CHECK (throws<std::length_error> ([&] { req.setPdu (big.data(), big.size()); }));
  CHECK (throws<std::length_error> ([&] { req.setSize (400); }));
  CHECK (throws<std::length_error> ([&] { req.setAduSize (400); }));
  CHECK (throws<std::out_of_range> ([&] { req.setByte (300, 1); }));
  CHECK (throws<std::out_of_range> ([&] { req.setWord (254, 1); }));
  CHECK (throws<std::out_of_range> ([&] { req.byte (300); }));
  CHECK (throws<std::out_of_range> ([&] { req.word (-2); }));
  CHECK (req.aduSize() == 6);
  req.setSize (255); // no room for the CRC
  CHECK (throws<std::out_of_range> ([&] { req.prepareToSend(); }));

  // PDU copied from another message
  Request tcp (Tcp);
  tcp.setPdu (copy);
  CHECK (tcp.size() == 5 && tcp.function() == ReadHoldingRegisters && tcp.quantity() == 2);

  // CRC
  Request withCrc (Rtu, Bytes ({ 10, 3, 0, 0, 0, 1 }));
  const uint16_t crc = RtuLayer::crc16 (withCrc.adu(), 6);
  CHECK (withCrc.prepareToSend());
  CHECK (withCrc.aduSize() == 8 && withCrc.crc() == crc && RtuLayer::checkMessage (withCrc));
  withCrc.setByte (4, 2);
  CHECK (! RtuLayer::checkMessage (withCrc));
  CHECK (throws<std::invalid_argument> ([] { Request (Rtu, Bytes ({ 10, 3 })).crc(); }));
  CHECK (! RtuLayer::checkMessage (Request (Rtu, Bytes ({ 10 }))));

  // Two messages are equal if they contain the same thing
  Request a (Rtu, Bytes ({ 10, 3, 0, 0, 0, 1 })), b (a), c (Rtu, Bytes ({ 10, 3, 0, 0, 0, 2 }));
  CHECK (a == b && ! (a != b) && a != c);

  // The bits of a response are after the function code and the byte count
  Response bits ( (Message (Rtu, Bytes ({ 10, 1, 1, 0x05 }))));
  CHECK (bits.bitValue (0) && ! bits.bitValue (1) && bits.bitValue (2));
  bits.setByteCount (2);
  bits.setBitValue (1, true);
  bits.setBitValue (9, true);
  CHECK (bits.function() == ReadCoils && bits.byte (2) == 0x07 && bits.byte (3) == 0x02);
}

static void slaveReports () {
  const uint8_t reply[] = { 0x42, 0xFF, 'o', 'k' };

  CHECK (SlaveReport<uint8_t> (4, reply).data() == "ok");
  CHECK (SlaveReport<uint8_t> (2, reply).data().empty());
  SlaveReport<uint8_t> only (1, reply); // some slaves only give their identifier
  CHECK (only.id() == 0x42 && ! only.status() && only.data().empty());
  CHECK (SlaveReport<uint32_t> (1, reply).data().empty());
  CHECK (SlaveReport<uint8_t> (-1, reply).size() == 0);
}

static void blocks () {
  const Table tables[] = { Coil, DiscreteInput, HoldingRegister, InputRegister };
  BufferedSlave s (10);

  for (Table t : tables) {
    CHECK (s.setBlock (t, 3) == 3);
  }
  CHECK (s.writeRegister (3, 303) == 1 && s.writeInputRegister (3, 403) == 1);
  CHECK (s.writeCoil (3, true) == 1 && s.writeDiscreteInput (3, true) == 1);
  for (Table t : tables) {
    CHECK (s.setBlock (t, 200) == 200);
    CHECK (s.setBlock (t, -5) == -1 && errno == EINVAL);
    CHECK (s.setBlock (t, 65537) == -1);
  }

  uint16_t r[200], i[200];
  bool c[200], d[200];
  CHECK (s.readRegisters (1, r, 200) == 200 && s.readInputRegisters (1, i, 200) == 200);
  CHECK (s.readCoils (1, c, 200) == 200 && s.readDiscreteInputs (1, d, 200) == 200);
  for (int n = 0; n < 200; n++) {
    CHECK (r[n] == (n == 2 ? 303 : 0) && i[n] == (n == 2 ? 403 : 0));
    CHECK (c[n] == (n == 2) && d[n] == (n == 2));
  }
  CHECK (s.setBlock (HoldingRegister, 0) == 0 && s.writeRegister (1, 1) == -1);
  CHECK (s.setBlock (HoldingRegister, 2) == 2 && s.readRegisters (1, r, 2) == 2 && r[0] == 0);
}

template <typename T>
static bool converts (const char * str, T expected) {
  T v = 0;
  strToT (v, str);
  return v == expected;
}

template <typename T>
static bool tooBig (const char * str) {
  return throws<std::out_of_range> ([&] { T v; strToT (v, str); });
}

static void texts () {
  CHECK (converts<int16_t> ("5", 5) && converts<int16_t> ("-7", -7));
  CHECK (converts<int16_t> ("-32768", INT16_MIN) && converts<int32_t> ("-5", -5));
  CHECK (converts<int64_t> ("-9000000000", -9000000000LL) && converts<uint16_t> ("0xFFFF", 0xFFFF));
  CHECK (converts<uint64_t> ("0xFFFFFFFFFFFFFFFF", UINT64_MAX));
  CHECK (converts<float> ("1.5", 1.5f) && converts<double> ("-2.25", -2.25));
  CHECK (converts<long double> ("1.5", 1.5L));
  CHECK (tooBig<int16_t> ("32768") && tooBig<int16_t> ("-32769") && tooBig<uint16_t> ("65536"));
  CHECK (tooBig<uint16_t> ("-1") && tooBig<uint64_t> ("-1") && tooBig<float> ("1e39"));

  int v = 3;
  CHECK (throws<std::invalid_argument> ([&] { strToT (v, "12abc"); }) && v == 3);
  CHECK (throws<std::invalid_argument> ([&] { strToT (v, ""); }));
}

int main () {
  messages();
  slaveReports();
  blocks();
  texts();
  return 0;
}
