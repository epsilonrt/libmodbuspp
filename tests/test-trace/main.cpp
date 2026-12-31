// The trace messages, of the library and of libmodbus, go to a function
// This test code is in the public domain.
#include <modbuspp.h>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <vector>
#include "../check.h"

using namespace Modbus;

static std::mutex mutex;
static std::vector<std::pair<TraceLevel, std::string>> lines;

static void store (TraceLevel level, const std::string & message) {
  std::lock_guard<std::mutex> lock (mutex);

  CHECK (message.find ('\n') == std::string::npos);
  lines.push_back (std::make_pair (level, message));
}

static size_t count (TraceLevel level, const std::string & text) {
  std::lock_guard<std::mutex> lock (mutex);
  size_t n = 0;

  for (const auto & l : lines) {
    n += (l.first == level && l.second.find (text) != std::string::npos);
  }
  return n;
}

int main () {
  Server srv (Tcp, "127.0.0.1", "15040");
  Master mb (Tcp, "127.0.0.1", "15040");
  uint16_t value;

  srv.addSlave (10).setBlock (HoldingRegister, 4);
  Slave & slv = mb.addSlave (10);
  CHECK (srv.open() && srv.run());
  CHECK (mb.setDebug (true));

  setTraceHandler (store);
  CHECK (mb.open());
  CHECK (count (TraceDebug, "Connecting to [127.0.0.1]:15040") == 1);

  // libmodbus writes a frame byte by byte, the function receives it at once
  CHECK (slv.readRegisters (1, &value) == 1);
  CHECK (count (TraceDebug, "[00][01][00][00][00][06][0A][03][00][00][00][01]") == 1);
  CHECK (count (TraceDebug, "<00><01><00><00><00><05><0A><03><02><00><00>") == 1);

  // An error, and errno is kept
  errno = 0;
  CHECK (slv.readRegisters (100, &value) == -1 && errno == EMBXILADD);
  CHECK (count (TraceError, "Illegal data address") >= 1);

  // The messages of the library itself, whose exceptions do not matter
  Request req (mb, ReadHoldingRegisters);
  req.setSlaveId (10);
  req.setStartingAdress (0);
  req.setQuantity (1);
  const size_t before = lines.size();
  CHECK (mb.sendRawMessage (req, true) > 0);
  CHECK (lines.size() > before);
  setTraceHandler ([] (TraceLevel, const std::string &) { throw std::runtime_error ("trace"); });
  Response rsp (mb);
  CHECK (mb.receiveResponse (rsp) > 0);
  CHECK (slv.readRegisters (1, &value) == 1);

  // Back to the standard output
  setTraceHandler (nullptr);
  const size_t after = lines.size();
  std::ostringstream out;
  std::streambuf * saved = std::cout.rdbuf (out.rdbuf());
  CHECK (mb.sendRawMessage (req, true) > 0);
  std::cout.rdbuf (saved);
  CHECK (lines.size() == after);
  CHECK (!out.str().empty());
  return 0;
}
