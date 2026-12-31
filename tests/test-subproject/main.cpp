/*
 * Program of a project that includes the sources of libmodbuspp
 */
#include <version.h>
#include <config.h>
#include <modbuspp/version.h>
#include <modbuspp.h>
#include <iostream>

#if !defined(USER_VERSION_H) || !defined(USER_CONFIG_H)
#error "The files of libmodbuspp hide those of the project"
#endif

int main() {
  Modbus::Master master(Modbus::Tcp, "127.0.0.1", "1502");
  Modbus::Slave &slave = master.addSlave(1);

  std::cout << "libmodbuspp " << MODBUSPP_VERSION_SHORT << std::endl;
  // Not opened: only checks that the library is linked and runs
  return (master.isOpen() || slave.number() != 1) ? 1 : 0;
}
