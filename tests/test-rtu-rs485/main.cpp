// The RS485 mode of the serial driver, chosen in a JSON file, is applied each time
// the port is opened. The driver is simulated: a pseudo-terminal does not have it.
// This test code is in the public domain.
#include <modbuspp.h>
#include <cstdarg>
#include <string>
#include <linux/serial.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include "../serial-line.h"

using namespace Modbus;

static bool supported; // by the simulated driver
static bool enabled; // mode of the port
static int changes;

// Instead of the one of the C library, also for libmodbuspp
#ifdef __GLIBC__
extern "C" int ioctl (int fd, unsigned long request, ...) noexcept {
#else
extern "C" int ioctl (int fd, int request, ...) {
#endif
  va_list ap;
  va_start (ap, request);
  void * arg = va_arg (ap, void *);
  va_end (ap);

  if (static_cast<unsigned> (request) == TIOCGRS485 || static_cast<unsigned> (request) == TIOCSRS485) {
    struct serial_rs485 * conf = static_cast<struct serial_rs485 *> (arg);

    if (! supported) {
      errno = ENOTTY;
      return -1;
    }
    if (static_cast<unsigned> (request) == TIOCGRS485) {
      *conf = serial_rs485();
      conf->flags = SER_RS485_RTS_ON_SEND | (enabled ? SER_RS485_ENABLED : 0);
    }
    else {
      CHECK (conf->flags & SER_RS485_RTS_ON_SEND); // the other settings are kept
      enabled = conf->flags & SER_RS485_ENABLED;
      changes++;
    }
    return 0;
  }
  return static_cast<int> (syscall (SYS_ioctl, fd, request, arg));
}

int main () {
  SerialLine line;
  std::string warnings;
  setTraceHandler ([&] (TraceLevel, const std::string & message) { warnings += message; });

  const std::string json = "{\"mode\":\"rtu\",\"connection\":\"" + line.port (0) +
                           "\",\"settings\":\"38400E1\",\"rtu\":{\"mode\":\"rs485\"}}";
  supported = true;
  {
    Server srv;
    CHECK (srv.setConfigFromText (json));
    CHECK (changes == 0 && srv.rtu().serialMode() == Rs485);
    for (int i = 0; i < 2; i++) {
      CHECK (srv.open() && enabled && warnings.empty());
      srv.close(); // the driver would keep the mode for the next program
      CHECK (! enabled);
    }
    // A port already in this mode, by the configuration of the system, stays so
    enabled = true;
    CHECK (srv.open() && enabled);
    srv.close();
    CHECK (enabled);
    enabled = false;
    // Back to RS232
    CHECK (srv.open() && srv.rtu().setSerialMode (Rs232) && ! enabled);
    srv.close();
    CHECK (srv.open() && ! enabled);
  }

  // The port is used all the same, with a warning
  supported = false;
  Server srv;
  CHECK (srv.setConfigFromText (json) && warnings.empty());
  CHECK (srv.open());
  CHECK (warnings.find (line.port (0) + ": the RS485 mode is not available") != std::string::npos);
  setTraceHandler (nullptr);
  return 0;
}
