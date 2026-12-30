// Values of 16 to 64 bits in the four orders of bytes and words, in a program and in
// the JSON file of a server. A compiler may only make a mistake when it optimizes:
// this test must also be built in Release mode.
// This test code is in the public domain.
#include <modbuspp.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include "../check.h"

using namespace Modbus;

static const struct {
  Endian endian;
  const char * name;
  bool swapWords, swapBytes;
} orders[] = {
  { EndianBigBig, "abcd", false, false },
  { EndianBigLittle, "cdab", true, false },
  { EndianLittleBig, "badc", false, true },
  { EndianLittleLittle, "dcba", true, true }
};

// The registers of a value, from its bytes with the most significant first
static void expected (const uint8_t * bytes, int nb, bool swapWords, bool swapBytes,
                      uint16_t * regs) {
  for (int i = 0; i < nb; i++) {
    const uint8_t * b = &bytes[2 * (swapWords ? nb - 1 - i : i)];

    regs[i] = static_cast<uint16_t> (swapBytes ? b[1] << 8 | b[0] : b[0] << 8 | b[1]);
  }
}

template <typename T>
static void test (const char * type, const char * text, T value, const uint8_t (&bytes)[sizeof (T)]) {
  const int nb = sizeof (T) / 2;

  for (const auto & o : orders) {
    uint16_t want[nb], got[nb] = { 0 };

    expected (bytes, nb, o.swapWords, o.swapBytes, want);

    // In the program
    Data<T> data (value);
    data.setEndianness (o.endian);
    CHECK (std::memcmp (data.registers().data(), want, sizeof (want)) == 0);

    // To the registers of a slave, and back
    BufferedSlave slave (1);
    CHECK (slave.setBlock (HoldingRegister, nb) == nb);
    CHECK (slave.writeRegister (1, data) == nb);
    CHECK (slave.readRegisters (1, got, nb) == nb);
    CHECK (std::memcmp (got, want, sizeof (want)) == 0);
    Data<T> back;
    back.setEndianness (o.endian);
    CHECK (slave.readRegister (1, back) == nb);
    CHECK (back.value() == value);

    // In the library
    const char * const file = "test-byte-order.json";
    std::ofstream (file) <<
      "{\"mode\":\"tcp\",\"connection\":\"127.0.0.1\",\"settings\":\"15060\",\"slaves\":[{\"id\":1,"
      "\"blocks\":[{\"table\":\"holding-register\",\"quantity\":1,\"data-type\":\"" << type <<
      "\",\"endian\":\"" << o.name << "\",\"values\":[" << text << "]}]}]}";
    Server server ((std::string (file)));
    std::remove (file);
    CHECK (server.slave (1).readRegisters (1, got, nb) == nb);
    CHECK (std::memcmp (got, want, sizeof (want)) == 0);
  }
}

int main () {

  // A single byte has no order. MSVC refused to compile SlaveReport<uint8_t>
  CHECK (swapWords<uint8_t> (0x12) == 0x12);
  CHECK (swapBytesInWords<uint8_t> (0x12) == 0x12);
  CHECK (SlaveReport<uint8_t>().id() == 0);

  test<uint16_t> ("uint16", "4660", 0x1234, { 0x12, 0x34 });
  test<int16_t> ("int16", "-2", -2, { 0xFF, 0xFE });
  test<uint32_t> ("uint32", "305419896", 0x12345678, { 0x12, 0x34, 0x56, 0x78 });
  test<int32_t> ("int32", "-2", -2, { 0xFF, 0xFF, 0xFF, 0xFE });
  test<uint64_t> ("uint64", "81985529216486895", 0x0123456789ABCDEFULL,
  { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF });
  test<int64_t> ("int64", "-81985529216486896", -0x0123456789ABCDF0LL,
  { 0xFE, 0xDC, 0xBA, 0x98, 0x76, 0x54, 0x32, 0x10 });
  test<float> ("float", "-1234.5", -1234.5F, { 0xC4, 0x9A, 0x50, 0x00 });
  test<double> ("double", "-1234.5", -1234.5, { 0xC0, 0x93, 0x4A, 0, 0, 0, 0, 0 });

  // The size of a long double depends on the system: only there and back
  for (const auto & o : orders) {
    const int nb = sizeof (long double) / 2;
    BufferedSlave slave (1);
    Data<long double> data (-1234.5L), back;

    data.setEndianness (o.endian);
    back.setEndianness (o.endian);
    CHECK (slave.setBlock (HoldingRegister, nb) == nb && slave.writeRegister (1, data) == nb);
    CHECK (slave.readRegister (1, back) == nb && back.value() == -1234.5L);
    CHECK (back.registers() == data.registers());
  }
  return 0;
}
