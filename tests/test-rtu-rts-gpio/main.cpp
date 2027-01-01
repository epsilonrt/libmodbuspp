// Direction of a RS485 driver given by a GPIO line, chosen in a JSON file.
// The chips are simulated: no line of the computer is used.
// This test code is in the public domain.
#include <modbuspp.h>
#include <cstdarg>
#include <cstring>
#include <stdexcept>
#include <string>
#include <linux/gpio.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include "../serial-line.h"

using namespace Modbus;

#ifdef GPIO_V2_GET_LINE_IOCTL

static std::string levels; // H or L at each change, . when the line is released
static int taken = -1; // line given to the program
static int lineFd = -1;
static int chipOpened = -1;
static int refusal; // errno of the next request

static void level (bool high) {
  const char c = high ? 'H' : 'L';

  if (levels.empty() || levels.back() != c) {
    levels += c;
  }
}

static int null () {
  return static_cast<int> (syscall (SYS_openat, AT_FDCWD, "/dev/null", O_RDWR, 0));
}

static int fakeOpen (const char * path, int flags, mode_t mode) {
  if (std::strncmp (path, "/dev/gpiochip", 13) == 0) {
    chipOpened = std::atoi (path + 13);
    if (chipOpened > 1) {
      errno = ENOENT;
      return -1;
    }
    return null();
  }
  return static_cast<int> (syscall (SYS_openat, AT_FDCWD, path, flags, mode));
}

// Instead of those of the C library, also for libmodbuspp
extern "C" int open (const char * path, int flags, ...) {
  va_list ap;
  va_start (ap, flags);
  const mode_t mode = flags & O_CREAT ? va_arg (ap, int) : 0;
  va_end (ap);
  return fakeOpen (path, flags, mode);
}

#ifdef __GLIBC__
extern "C" int open64 (const char * path, int flags, ...) {
  return fakeOpen (path, flags | O_LARGEFILE, 0666);
}

extern "C" int ioctl (int fd, unsigned long request, ...) noexcept {
#else
extern "C" int ioctl (int fd, int request, ...) {
#endif
  va_list ap;
  va_start (ap, request);
  void * arg = va_arg (ap, void *);
  va_end (ap);

  switch (static_cast<unsigned> (request)) {
    case GPIO_GET_CHIPINFO_IOCTL:
      std::strcpy (static_cast<gpiochip_info *> (arg)->label, "fake");
      static_cast<gpiochip_info *> (arg)->lines = 10;
      return 0;
    case GPIO_V2_GET_LINEINFO_IOCTL:
      std::strcpy (static_cast<gpio_v2_line_info *> (arg)->name, "GPIO");
      std::strcpy (static_cast<gpio_v2_line_info *> (arg)->consumer, "somebody");
      return 0;
    case GPIO_V2_GET_LINE_IOCTL: {
      gpio_v2_line_request * r = static_cast<gpio_v2_line_request *> (arg);
      if (refusal) {
        errno = refusal;
        return -1;
      }
      CHECK (r->num_lines == 1 && (r->config.flags & GPIO_V2_LINE_FLAG_OUTPUT));
      taken = r->offsets[0];
      r->fd = lineFd = null();
      level (r->config.attrs[0].attr.values & 1);
      return 0;
    }
    case GPIO_V2_LINE_SET_VALUES_IOCTL:
      CHECK (fd == lineFd);
      level (static_cast<gpio_v2_line_values *> (arg)->bits & 1);
      return 0;
  }
  return static_cast<int> (syscall (SYS_ioctl, fd, request, arg));
}

static std::string json (const std::string & port, const std::string & rtu) {
  return "{\"mode\":\"rtu\",\"connection\":\"" + port + "\",\"settings\":\"38400E1\",\"rtu\":{" +
         rtu + "},\"slaves\":[{\"id\":10}]}";
}

static bool refused (const std::string & rtu) {
  Master mb;

  try {
    mb.setConfigFromText (json ("port", rtu));
  }
  catch (const std::invalid_argument & e) {
    std::cout << e.what() << std::endl;
    return std::string (e.what()).find ("rts-gpio") != std::string::npos;
  }
  return false;
}

static bool lineIsOpen () {
  return fcntl (lineFd, F_GETFD) != -1;
}

int main () {
  SerialLine line;
  Server srv (Rtu, line.port (0), "38400E1");
  uint16_t value;
  srv.addSlave (10).setBlock (HoldingRegister, 1);
  CHECK (srv.open() && srv.run());

  // High when sending, as most of the drivers
  {
    Master mb;
    CHECK (mb.setConfigFromText (json (line.port (1), "\"rts\":\"down\",\"rts-gpio\":\"7\"")));
    CHECK (levels.empty() && mb.rtu().rtsGpio() == "gpiochip0 line 7");
    CHECK (mb.open() && chipOpened == 0 && taken == 7 && levels == "L");
    CHECK (mb.rtu().rtsGpio() == "gpiochip0 [fake] line 7 \"GPIO\"");
    CHECK (mb.slave (10).readRegisters (1, &value) == 1 && levels == "LHL");
    mb.close();
    CHECK (levels == "LHL" && ! lineIsOpen());
    CHECK (mb.open() && lineIsOpen() && levels == "LHL");

    // Another program uses it
    mb.close();
    refusal = EBUSY;
    CHECK (! mb.open() && errno == EBUSY);
    std::cout << mb.openError() << std::endl;
    CHECK (mb.openError().find (line.port (1) + ": Cannot use the line 7 of /dev/gpiochip0, used by somebody") == 0);
    refusal = 0;
  }
  // The opposite, on another chip
  levels.clear();
  {
    Master mb;
    CHECK (mb.setConfigFromText (json (line.port (1), "\"rts\":\"up\",\"rts-gpio\":\"1:8\"")));
    CHECK (mb.open() && chipOpened == 1 && taken == 8 && levels == "H");
    CHECK (mb.slave (10).readRegisters (1, &value) == 1 && levels == "HLH");
  }
  CHECK (! lineIsOpen());

  // The line is released if the port cannot be opened
  {
    Master mb (Rtu, "/dev/no-such-port", "38400E1");
    mb.rtu().setRts (RtsDown);
    mb.rtu().setRtsGpio (3);
    CHECK (! mb.open() && errno == ENOENT && taken == 3 && ! lineIsOpen());
    mb.rtu().setRtsGpio (10); // 10 lines: 0 to 9
    CHECK (! mb.open() && mb.openError().find ("its lines are 0 to 9") != std::string::npos);
    mb.rtu().setRtsGpio (1, 2);
    CHECK (! mb.open() && mb.openError().find ("gpiodetect") != std::string::npos);
    mb.rtu().setRtsGpio (1);
    mb.rtu().setRts (RtsNone);
    CHECK (! mb.open() && mb.openError().find ("needs the mode") != std::string::npos);
    mb.rtu().setCustomRts ([] (bool) {});
    CHECK (mb.rtu().rtsGpio().empty());
  }

  CHECK (refused ("\"rts-gpio\":\"7\"") && refused ("\"rts\":\"none\",\"rts-gpio\":\"7\""));
  for (const char * v : { "\"\"", "\"a\"", "\"1:\"", "\":1\"", "\"1:2:3\"", "-1", "1.5", "true", "\"0x7\"", "\"123456\"" }) {
    CHECK (refused (std::string ("\"rts\":\"down\",\"rts-gpio\":") + v));
  }
  Master number;
  CHECK (number.setConfigFromText (json ("port", "\"rts\":\"down\",\"rts-gpio\":7")));
  CHECK (number.rtu().rtsGpio() == "gpiochip0 line 7");
  return 0;
}

#else
int main () {
  std::cout << "Skipped: headers of Linux 5.10 needed" << std::endl;
  return 77;
}
#endif
