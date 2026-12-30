// Serial settings: what is written is used, or refused
// This test code is in the public domain.
#include <modbuspp.h>
#include <iostream>
#include <sstream>
#include "../check.h"
#ifndef _WIN32
#include <cstdlib>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#endif

using namespace Modbus;

static bool is (const std::string & settings, int baud, char parity, int stop) {
  Master mb (Rtu, "COM1", settings);

  return mb.rtu().baud() == baud && mb.rtu().parity() == parity && mb.rtu().stop() == stop;
}

static bool refused (const std::string & settings) {
  try {
    Master mb (Rtu, "COM1", settings);
  }
  catch (const std::invalid_argument & e) {
    std::cout << e.what() << std::endl;
    return std::string (e.what()).find ("\"" + settings + "\"") != std::string::npos;
  }
  return false;
}

#ifndef _WIN32
// Opens a port with these settings: returns its flags, and the warning of the debug mode
static tcflag_t openPort (const std::string & settings, bool debug, std::string & warning) {
  int fd = posix_openpt (O_RDWR | O_NOCTTY);
  CHECK (fd >= 0 && grantpt (fd) == 0 && unlockpt (fd) == 0);
  const std::string port = ptsname (fd);
  int keep = open (port.c_str(), O_RDWR | O_NOCTTY);
  CHECK (keep >= 0);

  Master mb (Rtu, port, settings);
  std::ostringstream err;
  mb.setDebug (debug);
  std::streambuf * saved = std::cerr.rdbuf (err.rdbuf());
  const bool ok = mb.open();
  std::cerr.rdbuf (saved);
  CHECK (ok);

  struct termios tio;
  CHECK (tcgetattr (keep, &tio) == 0);
  mb.close();
  close (keep);
  close (fd);
  warning = err.str();
  return tio.c_cflag;
}

static void ports () {
  std::string warning;

  CHECK (!(openPort ("9600N1", false, warning) & CSTOPB) && warning.empty());
  CHECK (!(openPort ("9600N1", true, warning) & CSTOPB));
  std::cout << warning;
  CHECK (warning.find ("8N1") != std::string::npos && warning.find ("8N2") != std::string::npos);
  CHECK ((openPort ("9600N", true, warning) & CSTOPB) && warning.empty());
  CHECK ((openPort ("9600N2", true, warning) & CSTOPB) && warning.empty());
  CHECK (!(openPort ("9600E1", true, warning) & CSTOPB) && warning.empty());
  CHECK ((openPort ("9600E2", true, warning) & CSTOPB) && !warning.empty());
}
#endif

int main () {
  // Settings of the Modbus specification: 11 bits per character
  CHECK (is ("38400E1", 38400, 'E', 1));
  CHECK (is ("9600O1", 9600, 'O', 1));
  CHECK (is ("115200N2", 115200, 'N', 2));

  // The other ones are used as they are written
  CHECK (is ("9600N1", 9600, 'N', 1));
  CHECK (is ("9600E2", 9600, 'E', 2));
  CHECK (is ("9600O2", 9600, 'O', 2));

  // Default values
  CHECK (is ("9600N", 9600, 'N', 2));
  CHECK (is ("9600E", 9600, 'E', 1));
  CHECK (is ("9600O", 9600, 'O', 1));
  CHECK (is ("9600", 9600, 'N', 2));
  CHECK (is ("E1", 19200, 'E', 1));
  CHECK (is ("", 19200, 'N', 2));

  for (const char * s : { "abc", "9600N3", "9600N0", "9600N12", "9600X1", "9600NE", "9600e1", "9600 E1",
         " 9600E1", "9600E1 ", "9600-8E1", "-9600E1", "0E1", "99999999999E1", "9600E1E1" }) {
    CHECK (refused (s));
  }
#ifndef _WIN32
  ports();
#endif
  return 0;
}
