// This test code is in the public domain.
#include <iostream>
#include <modbuspp.h>
#include <modbuspp/version.h>

int main () {
  Modbus::Master mb (Modbus::Tcp, "localhost", "1502");
  std::cout << "libmodbuspp " << MODBUSPP_VERSION << ", libmodbus "
            << LIBMODBUS_VERSION_STRING << std::endl;
  return mb.isValid() ? 0 : 1;
}
