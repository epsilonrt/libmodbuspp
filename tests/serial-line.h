// Two serial ports connected to each other, for the tests of the RTU mode.
// Linux and macOS: two pseudo-terminals, without any hardware.
// Everywhere: two real or virtual ports, connected together, with for example
//   MODBUSPP_TEST_PORTS=/dev/ttyUSB0,/dev/ttyUSB1 or MODBUSPP_TEST_PORTS=COM20,COM21
// This test code is in the public domain.
#pragma once
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
#ifndef _WIN32
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>
#endif
#include "check.h"

class SerialLine {
  public:
    SerialLine () : stop (false) {
      const char * ports = std::getenv ("MODBUSPP_TEST_PORTS");

      if (ports && *ports) {
        const std::string list (ports);
        const size_t comma = list.find (',');

        CHECK (comma != std::string::npos);
        name[0] = list.substr (0, comma);
        name[1] = list.substr (comma + 1);
        std::cout << "Serial ports: " << name[0] << ", " << name[1] << std::endl;
        return;
      }
#ifdef _WIN32
      std::cout << "Skipped: MODBUSPP_TEST_PORTS must give two connected ports" << std::endl;
      std::exit (77); // SKIP_RETURN_CODE
#else
      for (int i = 0; i < 2; i++) {
        struct termios tio;

        fd[i] = posix_openpt (O_RDWR | O_NOCTTY);
        CHECK (fd[i] >= 0 && grantpt (fd[i]) == 0 && unlockpt (fd[i]) == 0);
        name[i] = ptsname (fd[i]);
        // Kept open, so that the pseudo-terminal survives to a close
        keep[i] = open (name[i].c_str(), O_RDWR | O_NOCTTY);
        CHECK (keep[i] >= 0 && tcgetattr (keep[i], &tio) == 0);
        cfmakeraw (&tio);
        CHECK (tcsetattr (keep[i], TCSANOW, &tio) == 0);
        // Not for the programs started by the test
        fcntl (fd[i], F_SETFD, FD_CLOEXEC);
        fcntl (keep[i], F_SETFD, FD_CLOEXEC);
      }
      wire = std::thread (&SerialLine::run, this);
#endif
    }

    ~SerialLine () {
#ifndef _WIN32
      if (wire.joinable()) {
        stop = true;
        wire.join();
        for (int i = 0; i < 2; i++) {
          close (keep[i]);
          close (fd[i]);
        }
      }
#endif
    }

    const std::string & port (int i) const {
      return name[i];
    }

  private:
    SerialLine (const SerialLine &);
    SerialLine & operator= (const SerialLine &);
#ifndef _WIN32
    // The cable
    void run () {
      while (!stop) {
        struct pollfd fds[2] = { { fd[0], POLLIN, 0 }, { fd[1], POLLIN, 0 } };
        char buf[512];

        if (poll (fds, 2, 20) > 0) {
          for (int i = 0; i < 2; i++) {
            if (fds[i].revents & POLLIN) {
              ssize_t n = read (fd[i], buf, sizeof (buf));
              if (n > 0 && write (fd[1 - i], buf, n) != n) {
                std::cerr << "short write" << std::endl;
              }
            }
          }
        }
      }
    }
    int fd[2];
    int keep[2];
#endif
    std::string name[2];
    std::atomic<bool> stop;
    std::thread wire;
};
