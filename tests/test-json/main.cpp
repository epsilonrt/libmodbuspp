// A mistake in a JSON file is refused, with a message that gives its place.
// This test code is in the public domain.
#include <modbuspp.h>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "../check.h"

using namespace Modbus;

static const char * fileName = "test-json.json";

static std::string server (const std::string & blocks, const std::string & mode = "tcp") {
  return "{\"srv\":{\"mode\":\"" + mode + "\",\"connection\":\"127.0.0.1\",\"settings\":\"1502\","
         "\"slaves\":[{\"id\":10,\"blocks\":[" + blocks + "]}]}}";
}

// Loads this text as a T, and returns the error message
template <typename T>
static std::string load (const std::string & json, const std::string & key) {
  std::ofstream (fileName) << json;
  try {
    T device (fileName, key);
  }
  catch (const std::invalid_argument & e) {
    std::cout << e.what() << std::endl;
    return e.what();
  }
  return std::string();
}

static bool contains (const std::string & str, const std::string & what) {
  return str.find (what) != std::string::npos;
}

// The error of a server with this block gives the place, and what
static bool refused (const std::string & block, const std::string & what) {
  const std::string e = load<Server> (server ("{\"table\":\"coil\",\"quantity\":1}," + block), "srv");

  return contains (e, fileName) && contains (e, "slaves[0]: blocks[1]: ") && contains (e, what);
}

static std::string registers (const std::string & type, const std::string & values, int quantity = 1) {
  return "{\"table\":\"holding-register\",\"quantity\":" + std::to_string (quantity) +
         ",\"data-type\":\"" + type + "\",\"values\":[" + values + "]}";
}

static bool refusedValue (const std::string & type, const std::string & value) {
  return refused (registers (type, value), "invalid value " + value);
}

static void mistakes () {
  const std::string ok = "{\"table\":\"coil\",\"quantity\":4}";

  CHECK (load<Server> (server (ok), "srv").empty());
  // Without the name of an object: the file only describes one
  CHECK (load<Master> ("{\"mode\":\"tcp\",\"connection\":\"h\",\"settings\":\"1\"}", "").empty());
  CHECK (load<Master> ("{\"mode\":\"tcp\",\"connection\":\"h\",\"settings\":\"1\"}", "mb").empty());

  // Names and mandatory keys
  CHECK (contains (load<Server> (server (ok), "typo"), "\"typo\" is missing"));
  CHECK (contains (load<Server> (server (ok, "TCP"), "srv"), "\"TCP\" for \"mode\", expected: rtu, tcp"));
  CHECK (contains (load<Master> ("{\"mb\":{\"mode\":\"tcp\",\"settings\":\"1\"}}", "mb"), "\"connection\" is missing"));
  CHECK (contains (load<Master> ("{\"mb\":{\"mode\":\"tcp\",\"connection\":\"h\",\"settings\":1502}}", "mb"), "\"settings\""));
  CHECK (contains (load<Master> ("{\"mb\":[1]}", "mb"), "\"connection\" is missing"));
  CHECK (! load<Master> ("{\"mb\":", "mb").empty());
  CHECK (contains (load<Master> ("{\"mode\":\"tcp\",\"connection\":\"h\",\"settings\":\"1\",\"slaves\":[{\"id\":1},{}]}", ""),
                   "slaves[1]: \"id\" is missing"));
  CHECK (contains (load<Master> ("{\"mode\":\"tcp\",\"connection\":\"h\",\"settings\":\"1\",\"response-timeout\":-5}", ""),
                   "\"response-timeout\" cannot be negative"));
  CHECK (contains (load<Router> ("{\"r\":{\"mode\":\"tcp\",\"connection\":\"h\",\"settings\":\"1\",\"masters\":[{\"mode\":\"tcp\"}]}}", "r"),
                   "masters[0]: \"name\" is missing"));

  // Blocks
  CHECK (refused ("{\"table\":\"coil\"}", "\"quantity\" is missing"));
  CHECK (refused ("{\"quantity\":4}", "\"table\" is missing"));
  CHECK (refused ("{\"table\":\"holding-registers\",\"quantity\":4}", "\"holding-registers\" for \"table\""));
  CHECK (refused ("{\"table\":\"coil\",\"quantity\":-3}", "-3 for \"quantity\""));
  CHECK (refused ("{\"table\":\"coil\",\"quantity\":5000000000}", "\"quantity\""));
  CHECK (refused ("{\"table\":\"holding-register\",\"quantity\":40000,\"data-type\":\"double\"}", "\"quantity\""));
  CHECK (refused (registers ("float32", "1.5"), "\"float32\" for \"data-type\""));
  CHECK (refused ("{\"table\":\"holding-register\",\"quantity\":1,\"endian\":\"abdc\",\"values\":[1]}", "\"endian\""));
  CHECK (refused ("{\"table\":\"coil\",\"quantity\":4,\"values\":1}", "\"values\" must be an array"));

  // Values
  CHECK (refusedValue ("uint16", "70000") && refusedValue ("uint16", "-1"));
  CHECK (refusedValue ("uint64", "-1") && refusedValue ("int64", "9223372036854775808"));
  CHECK (refusedValue ("int16", "32768") && refusedValue ("int16", "-32769"));
  CHECK (refusedValue ("uint16", "1.5") && refusedValue ("uint16", "null"));
  CHECK (refusedValue ("uint16", "\"12abc\"") && refusedValue ("uint16", "\"0x10000\""));
  CHECK (refusedValue ("float", "1e+39") && refusedValue ("float", "\"abc\""));
  CHECK (refused (registers ("uint16", "1,2"), "too small"));
  CHECK (refused ("{\"table\":\"coil\",\"quantity\":4,\"values\":[2]}", "invalid value 2"));
  CHECK (refused ("{\"table\":\"coil\",\"quantity\":4,\"values\":[\"0x100\"]}", "\"0x100\""));
  CHECK (refused ("{\"table\":\"coil\",\"quantity\":1,\"values\":[0,1]}", "too small"));
}

static void values () {
  std::ofstream (fileName) << server (
    registers ("int16", "\"25\",\"-7\",-32768,12.0", 4) +
    ",{\"table\":\"input-register\",\"quantity\":4,\"starting-address\":100,\"data-type\":\"longdouble\",\"values\":[\"1.5\",-2]}"
    ",{\"table\":\"coil\",\"quantity\":12,\"values\":[\"0x5A\",true,1,false]}"
    ",{\"table\":\"discrete-input\",\"quantity\":6,\"starting-address\":5,\"values-address\":7,\"values\":[\"0x0F\"]}");
  Server srv (fileName, "srv");
  BufferedSlave & s = srv.slave (10);

  Data<int16_t> i[4];
  const int16_t expected[] = { 25, -7, -32768, 12 };
  CHECK (s.readRegisters (1, i, 4) == 4);
  for (int n = 0; n < 4; n++) {
    CHECK (i[n].value() == expected[n]);
  }

  // Without values-address, the values are at the beginning of the block
  Data<long double> f[2];
  const int size = sizeof (long double) / 2;
  CHECK (s.readInputRegisters (100, f, 2) == 2 * size);
  CHECK (f[0].value() == 1.5L && f[1].value() == -2.L);

  bool bits[12];
  const bool byte[] = { false, true, false, true, true, false, true, false, true, true, false, false };
  CHECK (s.readCoils (1, bits, 12) == 12);
  for (int n = 0; n < 12; n++) {
    CHECK (bits[n] == byte[n]);
  }
  CHECK (s.readDiscreteInputs (5, bits, 6) == 6);
  for (int n = 0; n < 6; n++) {
    CHECK (bits[n] == (n >= 2));
  }
}

// The warnings given when this text is loaded as a T
template <typename T>
static std::string warnings (const std::string & json, const std::string & key = std::string()) {
  std::string text;

  setTraceHandler ([&text] (TraceLevel level, const std::string & message) {
    // The RS485 mode of the serial driver only exists on Linux
    if (level == TraceWarning && ! contains (message, "the RS485 mode is not available")) {
      text += message + "\n";
    }
  });
  T device;
  CHECK (device.setConfigFromText (json, key));
  setTraceHandler (nullptr);
  std::cout << text;
  return text;
}

static std::string device (const std::string & more) {
  return "{\"mode\":\"tcp\",\"connection\":\"127.0.0.1\",\"settings\":\"1502\"" + more + "}";
}

static void texts () {
  // The same rules as with a file, without its name in the messages
  Server srv;
  bool caught = false;
  try {
    srv.setConfigFromText (server ("{\"table\":\"coil\"}"), "srv");
  }
  catch (const std::invalid_argument & e) {
    caught = std::string (e.what()) == "slaves[0]: blocks[0]: \"quantity\" is missing";
  }
  CHECK (caught);

  // The name is not needed for a single object
  Server one;
  CHECK (one.setConfigFromText (server ("{\"table\":\"coil\",\"quantity\":1}")));
  CHECK (one.hasSlave (10) && ! one.setConfigFromText (device ("")));
  Server second;
  CHECK (second.setConfigFromText ("{\"_author\":{\"x\":1},\"a\":" + device ("") + "}"));
  const std::string two = "{\"a\":" + device ("") + ",\"b\":" + device ("") + "}";
  CHECK (contains (load<Server> (two, ""), "the name of an object is needed, among: a, b"));
  CHECK (contains (load<Server> (two, "c"), "\"c\" is missing, this file describes: a, b"));
  CHECK (load<Server> (two, "b").empty());
}

static void unknownKeys () {
  const std::string slaves = ",\"slaves\":[{\"id\":10}]";

  CHECK (warnings<Server> (device (",\"_note\":1,\"name\":\"n\"")).empty());
  CHECK (warnings<Server> (device (",\"rtu\":{\"rst\":\"up\"},\"Debug\":true")) ==
         "WARNING unknown key \"Debug\", ignored\nWARNING rtu: unknown key \"rst\", ignored\n");
  CHECK (contains (warnings<Server> (server ("{\"table\":\"coil\",\"quantity\":1,\"value\":[1]}")),
                   "slaves[0]: blocks[0]: unknown key \"value\""));
  // Useful somewhere else only
  CHECK (contains (warnings<Master> (device (",\"max-clients\":3")), "\"max-clients\""));
  CHECK (contains (warnings<Router> (device (slaves)), "\"slaves\""));
  CHECK (contains (warnings<Server> (device (",\"masters\":[]")), "\"masters\""));

  const std::string line = device (slaves + ",\"slave\":1,\"name\":\"");
  const std::string text = warnings<Router> (device (",\"masters\":[" +
      line.substr (0, line.size() - 1) + "a\"}," + line.substr (0, line.size() - 1) + "b\"}]"));
  CHECK (contains (text, "masters[1]: unknown key \"slave\""));
  CHECK (contains (text, "masters[1]: slaves[0]: the slave 10 is also in masters[0]"));
}

static void quirks () {
  const std::string slaves = ",\"slaves\":[{\"id\":250}]";

  CHECK (contains (load<Server> (device (slaves), ""), "slaves[0]: "));
  // At the end of the object: the order of the keys does not matter
  CHECK (load<Server> (device (slaves + ",\"max-slave-quirk\":true"), "").empty());
  CHECK (load<Master> (device (slaves + ",\"max-slave-quirk\":true,\"broadcast-reply-quirk\":true"), "").empty());

  Server srv;
  CHECK (srv.setConfigFromText (device (",\"indication-timeout\":2500")));
  CHECK (srv.indicationTimeout() == 2.5);
  CHECK (contains (load<Server> (device (",\"indication-timeout\":-1"), ""), "cannot be negative"));
}

// The files of the examples, and those of the documentation, have no warning
static void examples (const std::string & list) {
  std::istringstream files (list);
  std::string name;
  int count = 0;

  while (std::getline (files, name, ',')) {
    std::ifstream file (name);
    std::stringstream content;
    CHECK (file.is_open());
    content << file.rdbuf();
    const std::string text = content.str();
    const bool markdown = name.substr (name.size() - 3) == ".md";

    for (size_t start = 0; start != std::string::npos;) {
      std::string json = text;
      size_t next = std::string::npos;

      if (markdown) {
        const size_t begin = text.find ("```json", start);
        if (begin == std::string::npos) {
          break;
        }
        const size_t end = text.find ("```", begin + 7);
        CHECK (end != std::string::npos);
        json = text.substr (begin + 7, end - begin - 7);
        next = end + 3;
      }
      std::cout << name << std::endl;
      CHECK ( (contains (json, "\"masters\"") ? warnings<Router> (json) :
               contains (json, "\"blocks\"") ? warnings<Server> (json) :
               warnings<Master> (json)).empty());
      count++;
      start = next;
    }
  }
  CHECK (count > 15);
}

int main (int argc, char ** argv) {
  mistakes();
  values();
  texts();
  unknownKeys();
  quirks();
  if (argc > 1) {
    examples (argv[1]);
  }
  std::remove (fileName);
  return 0;
}
