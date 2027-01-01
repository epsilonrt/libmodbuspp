# libmodbuspp

[![Release](https://img.shields.io/github/v/release/epsilonrt/libmodbuspp)](https://github.com/epsilonrt/libmodbuspp/releases)
[![Test Linux](https://github.com/epsilonrt/libmodbuspp/actions/workflows/test_linux.yml/badge.svg?branch=master)](https://github.com/epsilonrt/libmodbuspp/actions/workflows/test_linux.yml)
[![Test macOS](https://github.com/epsilonrt/libmodbuspp/actions/workflows/test_macos.yml/badge.svg?branch=master)](https://github.com/epsilonrt/libmodbuspp/actions/workflows/test_macos.yml)
[![Test Windows](https://github.com/epsilonrt/libmodbuspp/actions/workflows/test_windows.yml/badge.svg?branch=master)](https://github.com/epsilonrt/libmodbuspp/actions/workflows/test_windows.yml)
[![Build Linux Package](https://github.com/epsilonrt/libmodbuspp/actions/workflows/ci_package_linux.yml/badge.svg?branch=master)](https://github.com/epsilonrt/libmodbuspp/actions/workflows/ci_package_linux.yml)
[![Build macOS Package](https://github.com/epsilonrt/libmodbuspp/actions/workflows/ci_package_macos.yml/badge.svg?branch=master)](https://github.com/epsilonrt/libmodbuspp/actions/workflows/ci_package_macos.yml)
[![Documentation](https://github.com/epsilonrt/libmodbuspp/actions/workflows/doxygen-gh-pages.yml/badge.svg?branch=master)](https://github.com/epsilonrt/libmodbuspp/actions/workflows/doxygen-gh-pages.yml)

_C++ library for Modbus masters, servers and routers_

## Abstract

A C++ library to write Modbus masters (clients), servers (slaves) and routers, 
over serial lines (RTU) or Ethernet (TCP). They can be configured with JSON files.
It includes its own patched copy of [libmodbus](https://libmodbus.org/).
libmodbuspp is a free software library.
libmodbuspp will be used in version 2 of the utility [mbpoll](https://github.com/epsilonrt/mbpoll).
Like libmodbus, libmodbuspp is cross-platform and can be compiled on
Gnu/Linux and other Unix, Windows™ and macOS™.

The [Modbus::Master](https://epsilonrt.github.io/libmodbuspp/classModbus_1_1Master.html)
class allows you to design clients (also called masters), who communicate with 
servers (also called slaves).
That is, Modbus::Master can read or write data to slaves.
To do this, Modbus::Master is associated with the 
[Modbus::Slave](https://epsilonrt.github.io/libmodbuspp/classModbus_1_1Slave.html) 
class which allows to perform the read and write operations, 
here is an example of use:

```cpp
uint16_t values[2]; // array to store the values of the input registers
Master mb (Rtu, "COM1", "19200E1"); // new master on RTU
Slave & slv = mb.addSlave (33); // to the slave at address 33
mb.open(); // open a connection
slv.readInputRegisters (1, values, 2);
cout << values[0] << endl;
cout << values[1] << endl;
```

This example reads the input registers number 1 and 2 of the MODBUS slave 
(server) at address 33. The source code of this program is searchable
in the examples folder 
[read-input-registers](https://github.com/epsilonrt/libmodbuspp/blob/master/examples/master/read-input-registers/main.cpp)

The [Modbus::Server](https://epsilonrt.github.io/libmodbuspp/classModbus_1_1Server.html) 
class is used to design servers. An object of the class Modbus::Server allows to 
implement one or **more** slaves that can be dissociated by the use of a different address.
The Modbus::Server class is associated with the 
[Modbus::BufferedSlave](https://epsilonrt.github.io/libmodbuspp/classModbus_1_1BufferedSlave.html) 
class to implement slaves.
Modbus::BufferedSlave used by Modbus::Server is derived from Modbus::Slave
used by Modbus::Master, it allows to define data blocks corresponding to each 
MODBUS entity: input registers, discrete inputs, holding registers and coils. 

Here is an example of use:

```cpp
// ModBus Data
bool daylight;// daylight saving time, true = summer time
Data<int32_t> gmtoff; // GMT offset, +/- seconds
uint16_t mb_time[8]; // date and time
Server srv (Tcp, "127.0.0.1", "1502"); // new Modbus Server on TCP/IP
BufferedSlave & slv = srv.addSlave (10); // Adding a new slave to the server
// defines the data blocks of our slave slv
slv.setBlock (InputRegister, 8); // date and time
slv.setBlock (HoldingRegister, 2); // GMT offset, +/- seconds
slv.setBlock (Coil, 1); // daylight saving time, ON = summer time
//...
slv.writeCoil (1, daylight);
slv.writeRegister (1, gmtoff);
if (srv.open ()) { // open a connection
  for (;;) {
    now = time (nullptr);
    if (now > before) {
      before = now;
      // update daylight saving time from coil
      slv.readCoil (1, daylight);
      // update GMT offset from holding register
      slv.readRegister (1, gmtoff);
      // calculate the epoch time
      now += (daylight ? 3600 : 0) + gmtoff;
      t = gmtime (&now);
      mb_time[0] = t->tm_sec;
      mb_time[1] = t->tm_min;
      mb_time[2] = t->tm_hour;
      mb_time[3] = t->tm_mday;
      mb_time[4] = t->tm_mon + 1;
      mb_time[5] = t->tm_year + 1900;
      mb_time[6] = t->tm_wday;
      mb_time[7] = t->tm_yday + 1;
      // update the input registers
      slv.writeInputRegisters (1, mb_time, 8);
    }
    srv.poll (100);
  }
}
```

This example realizes a MODBUS time server which has the slave address 10.
The source code of this program is searchable in the examples folder
[clock-server](https://github.com/epsilonrt/libmodbuspp/blob/master/examples/server/clock-server/main.cpp).

As can be seen in this example libmodbuspp also has a template class
[Modbus::Data](https://epsilonrt.github.io/libmodbuspp/classModbus_1_1Data.html)
that allows to easily manage registers of a size greater than or 
equal to 16 bits. This class allows you to manipulate all arithmetic types int, 
long, float, double... in the form of MODBUS registers in a transparent manner 
for the user.
The default storage order of bytes and words is the big Endian but
can be chosen when declaring the variable using enumeration
[Modbus::Endian](https://epsilonrt.github.io/libmodbuspp/namespaceModbus.html#a64c21ecb024ca9647d853c9439f850d2), 
for example:

```cpp
Data<float,EndianBigLittle> voltage;
```

allows to define a floating number (32-bit) with a byte order in big Endian 
and a word organization in little Endian (CDAB).

A Modbus::BufferedSlave object is also able to relay the requests it receives to:

* "real" slaves connected by RTU (or TCP) to the machine running
the server (Modbus::Server).
* callback functions that the user of the library can define in order to
to perform a custom processing of requests.

The processing of messages by the callback functions is simplified thanks to the 
[Modbus::Request](https://epsilonrt.github.io/libmodbuspp/classModbus_1_1Request.html) 
and [Modbus::Response](https://epsilonrt.github.io/libmodbuspp/classModbus_1_1Response.html) 
classes (derived from the 
[Modbus::Message](https://epsilonrt.github.io/libmodbuspp/classModbus_1_1Message.html) class).

The Server class is used to intercept received messages.  
The installation of the callback function is performed by Server::setMessageCallback().  
The function thus installed will be called if the slave address (unit identifier) 
does not correspond to any slave registered by Server::addSlave().  
This will make it possible to process MODBUS messages not supported by libmodbus 
or, to route the messages to links not supported by libmodbus.  
Here is an example of a callback function:

```cpp
int messageHandler (Message * req, Device * dev) {
  cout << "Receive message, size : " << req->aduSize() << endl;
  if (req->function() == ReadInputRegisters) {
    // the dummy word will be the returned value, incremented after each reading
    static uint16_t dummy = 1; 
    // get request parameters
    uint16_t N = req->quantity();
    // build response, see page 16 of MODBUS Application Protocol Specification
    Response rsp (*req); // uses copy constructor to keep transaction id
    rsp.setSize(1); // keep until function code
    if (N < 1 || N > 125) { // the request comes from the network: check it
      rsp.setExceptionCode (IllegalDataValue);
    }
    else {
      rsp.setByteCount (N * 2);
      for (uint16_t i = 0; i < N; i++) { // from the first value of the response
        rsp.setRegisterValue (i, dummy++);
      }
    }
    return dev->sendRawMessage (rsp, true);
  }
  return 0;
}
```

The [callback-server-json](https://github.com/epsilonrt/libmodbuspp/blob/master/examples/server/callback-server-json/main.cpp) 
example illustrates this functionality.

The [Modbus::Router](https://epsilonrt.github.io/libmodbuspp/classModbus_1_1Router.html) 
class performs a MODBUS message routing using the additional 
address which is a byte which precedes the byte of the function code. 
This additional address is also called "Unit Identifier" in MODBUS-TCP and 
address fields or slave address in MODBUS-OSL.

A Router object is in permanent listening on its link from the outside, it is 
seen by the remote client as a server which groups all the slaves connected on 
the link or links from the inside.

As the Router class is derived from the Server class, it also makes it possible 
to create slaves consisting only of primary tables (discrete inputs, 
input registers, etc.) in memory.

Whether outside or inside, the links can be over TCP-IP or serial link (RTU).

The connection from the outside is configured either with setBackend() or with 
setConfig() (or the corresponding variants of the Router constructor).

Inside bindings are added using addMaster() methods. This makes sense because 
these links control slaves. As the MODBUS masters do not have an address on the 
bus, they are identified by a name.

Here is a diagram showing an example of use:

![Router example](doc/images/router.png)

The routing elements are BufferedSlave which are added using addSlave(). 
The master parameter indicates the route to take to communicate with this slave. 
If this parameter is zero, the slave is made up only of primary tables. 
The slaves are naturally identified by the identifiers (additional address).

The router is a slave for the remote client and a master for its own slaves. It
forwards the request as it is to the slave, and returns its response, or its
exception, to the client. All the functions are routed. If the slave does not
answer, the client receives exception 11 (gateway target device failed to
respond), and exception 10 if the link to the slave is lost.
The tables ("blocks") declared for a routed slave are not used, and may be
omitted: only the slave knows what it has.

Several TCP clients may be connected to the router at the same time, see
[below](#several-tcp-clients).

All this can be described in a JSON file, which allows you to simply modify the 
routing structure without having to recompile.

The [json file](https://github.com/epsilonrt/libmodbuspp/blob/master/examples/router/router-json/router-tcp-rs232-virtual.json)
below corresponds to the description of a router listening on TCP-IP 
(port 1502 of localhost). It has two routing links to a hardware serial link 
(`/dev/ttyUSB0`) where slave 33 is located (SolarPi pressure sensor) and a virtual 
serial link (`/dev/tnt0`) where slave 10 is located 
([clock-server-json](https://github.com/epsilonrt/libmodbuspp/blob/master/examples/server/clock-server-json)):

```json
{
  "modbuspp-router": {
    "mode": "tcp",
    "connection": "localhost",
    "settings": "1502",
    "recovery-link": true,
    "debug": true,
    "response-timeout": 500,
    "byte-timeout": 500,
    "masters": [
      {
        "name": "rs232",
        "mode": "rtu",
        "connection": "/dev/ttyUSB0",
        "settings": "38400E1",
        "debug": true,
        "response-timeout": 500,
        "byte-timeout": 500,
        "slaves": [
          {
            "id": 33,
            "blocks": [
              {
                "table": "input-register",
                "quantity": 6
              },
              {
                "table": "holding-register",
                "quantity": 8
              }
            ]
          }
        ]
      },
      {
        "name": "virtual-clock",
        "mode": "rtu",
        "connection": "/dev/tnt0",
        "settings": "38400E1",
        "debug": true,
        "response-timeout": 3000,
        "byte-timeout": 500,
        "slaves": [
          {
            "id": 10,
            "blocks": [
              {
                "table": "input-register",
                "quantity": 8
              },
              {
                "table": "holding-register",
                "quantity": 2
              },
              {
                "table": "coil",
                "quantity": 1
              }
            ]
          }
        ]
      }
    ]
  }
}
```

The program to perform this routing is very simple :

```cpp
string  jsonfile = argv[1];
Router router (jsonfile, "modbuspp-router");

if (router.open ()) {

  router.run();
  while (router.isOpen()) {

    std::this_thread::sleep_for (std::chrono::milliseconds (200));
  }
}
```

How beautiful is that ? :-)

The source code of this program is searchable in the examples folder
[router-json](https://github.com/epsilonrt/libmodbuspp/blob/master/examples/router/router-json/main.cpp).

The syntax of JSON files is described in the page [JSON](https://github.com/epsilonrt/libmodbuspp/blob/master/doc/modbuspp_json.md) of the documentation.

### Silence between RTU frames

Modbus RTU requires a silence of 3.5 characters before each frame (1.75 ms above
19200 bauds), otherwise the slave may ignore it. The original libmodbus does not
wait for it; the one included in libmodbuspp does. Only the missing part of the
silence is waited for.

### Late responses and broadcast requests of a master

If a slave responds after the response timeout, its response must not be taken for
that of the next request. In TCP, the responses are numbered: the master skips the
late ones. In RTU, after a timeout, the master waits for this late
response before its next request, and discards it. This takes at most another
response timeout (1 s at most), and nothing if the program has already waited for
that long. Choose a response timeout longer than the slowest response.

In RTU, a write request to the address 0 (broadcast) has no response: the function returns
after 200 ms, the time given to the slaves to execute it, or after the response
timeout if it is shorter. Nothing tells whether a slave has executed it.

### Servers and routers in RTU

The original libmodbus only receives, in RTU, the requests sent to one slave
(that of the context) or to all (broadcast). A server with several slaves, or a
router, needs those of all its slaves. libmodbuspp therefore includes its own copy
of libmodbus, with a patch that adds _modbus_rtu_set_accepted_slaves()_. No fork
of libmodbus has to be installed any more.

Other slaves may be connected to the same line: the server follows their
exchanges with the master, and ignores them.

With `recovery-link`, a server or a router whose serial port disappears tries to
open it again every second. As the number of a USB adapter may change, use its
name in `/dev/serial/by-id`.

A write request to the address 0 (broadcast) is executed by all the slaves of the
server, without response. A router does not forward it to its other links.

### Several TCP clients

A server or a router in TCP accepts several clients at the same time, 8 by
default. This maximum may be changed with `Server::setMaxClients()`, or
`max-clients` in the JSON file, from 1 to 60. A new client beyond the maximum
takes the place of the one that has been silent for the longest time.

The clients are served in turn, one request at a time. There is therefore only
one exchange at a time on the RS485 line of a router. If a slave does not
answer, all the clients wait for the end of its response timeout: choose a short
`response-timeout` for the masters of the router, and a longer one for its
clients.

### Server in a thread

After `run()`, the server and the callbacks run in their own thread. Nothing
protects the blocks of a slave if the program changes them at the same time: a
client may read a 32-bit value of which only one half is new. If this matters, use
`poll()` and change the blocks between two calls.

If a callback throws an exception, the server writes it on the standard error
output and goes on. A callback may call `terminate()` or `close()`.

### Why a connection fails

If `open()` returns false, `openError()` gives the port or the host, and the reason:

    /dev/ttyUSB0: Permission denied
    plc1:502: Host or service not found

For a router, it is that of the master that cannot be opened.

### Messages of the debug mode

They are written on the standard output and on the standard error. A program may
receive them instead, one line at a time, for example for its log file:

```cpp
Modbus::setTraceHandler ([] (Modbus::TraceLevel level, const std::string & message) {
  // level: TraceDebug, TraceWarning or TraceError
  logfile << message << std::endl;
});
```

This function may be called by several threads at the same time.

### Direction of a RS485 driver

If the adapter does not manage it, `RtuLayer::setRts()` uses the RTS signal of the
port. On Linux, `RtuLayer::setRtsGpio()` replaces this signal by a GPIO line, without
root privileges; in a JSON file, this is the key `rts-gpio`:

```cpp
mb.rtu().setRts (Modbus::RtsDown); // high when sending
mb.rtu().setRtsGpio (7); // line 7 of /dev/gpiochip0
```

`RtuLayer::setCustomRts()` replaces it by any function (not on Windows):

```cpp
mb.rtu().setCustomRts ([&gpio] (bool on) { gpio.write (on); });
mb.rtu().setRts (Modbus::RtsUp); // true before sending, false after
```

### The libmodbus included in libmodbuspp

The libmodbus of the system, if there is one, is neither used nor modified.
Two consequences:

* `libmodbuspp.so` does not export the C functions `modbus_*`. A program that
  calls them on `context()` must use the C++ methods instead, for example
  `Device::enableQuirks()` or `RtuLayer::setCustomRts()`.
* The static library contains these functions with a prefix, `modbuspp_modbus_*`: a
  program may also use another libmodbus.

## Quickstart guide

libmodbuspp comes with full documentation in manual and [html](https://epsilonrt.github.io/libmodbuspp/) format.

### Installation

The fastest and safest way to install libmodbuspp on Debian, Armbian, Raspbian ... 
is to use the APT repository from [epsilonrt.fr](http://apt.epsilonrt.fr), 
so you should do the following :

    wget -O- https://apt.epsilonrt.fr/piduino-key.asc | sudo gpg --dearmor --yes --output /usr/share/keyrings/piduino-archive-keyring.gpg
    echo "deb [arch=$(dpkg --print-architecture) signed-by=/usr/share/keyrings/piduino-archive-keyring.gpg] http://apt.epsilonrt.fr $(lsb_release -c -s) piduino" | sudo tee /etc/apt/sources.list.d/piduino.list
    sudo apt update
    sudo apt install libmodbuspp-dev libmodbuspp-doc 

This repository provides libmodbuspp packages for Debian and Raspberry Pi OS: `amd64` and `arm64` on `bookworm` and `trixie`, `armhf` on `bookworm` only (all Raspberry Pi models, including Pi 1 and Zero, since version 1.4.1).  

### Installation on macOS

Each release provides `libmodbuspp_X.Y.Z_macos_universal.pkg`, for Intel and Apple
Silicon Macs, macOS 11 or later. It installs in `/usr/local` the shared and static
libraries, the headers, the files for CMake and pkg-config, and a manual page for each
class (`man Modbus_Master`). Nothing else is needed.

This package is neither signed nor notarized by Apple: macOS blocks it when it is
opened from the Finder. Allow it in System Settings > Privacy & Security, or install it
from a terminal:

    sudo installer -pkg libmodbuspp_X.Y.Z_macos_universal.pkg -target /

macOS cannot remove a package. To uninstall it:

    pkgutil --only-files --files fr.epsilonrt.libmodbuspp | sed 's|^|/|' | tr '\n' '\0' | sudo xargs -0 rm
    sudo pkgutil --forget fr.epsilonrt.libmodbuspp

### Build from sources

You need git, CMake 3.16 or later and a C/C++ compiler: GCC or Clang on Linux and
macOS, Visual Studio or MinGW-w64 on Windows. The commands are the same everywhere:

    git clone --recursive https://github.com/epsilonrt/libmodbuspp.git
    cd libmodbuspp
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build -C Release
    cmake --install build --config Release

Add `-DMODBUSPP_WITH_STATIC=ON` to also build the static library. The archives
"Source code" of GitHub do not contain the submodules, use the `-full.tar.gz` one
of the release.

In the `CMakeLists.txt` of your project:

```cmake
find_package(modbuspp CONFIG REQUIRED)
target_link_libraries(my-program PRIVATE modbuspp::modbuspp) # or modbuspp::modbuspp-static
```

You can also include the sources of libmodbuspp in your project, for example as a git
submodule (`git submodule update --init --recursive`), with no library to install:

```cmake
add_subdirectory(3rdparty/libmodbuspp EXCLUDE_FROM_ALL)
target_link_libraries(my-program PRIVATE modbuspp::modbuspp-static) # or modbuspp::modbuspp
```

The tests, the packages and the installation of libmodbuspp are then disabled.

### How To build an example ?

Here is a complete example that can be compiled without error:

```cpp
#include <iostream>
#include <string>
#include <modbuspp.h>

using namespace std;
using namespace Modbus;

int main (int argc, char **argv) {
  string port ("/dev/ttyUSB0");

  Master mb (Rtu, port , "38400E1"); // new master on RTU
  Slave & slv = mb.addSlave (33); // to the slave at address 33

  if (mb.open ()) { // open a connection
    // success, do what you want here
    uint16_t values[2];

    if (slv.readInputRegisters (1, values, 2) == 2) {

      cout << "R0=" << values[0] << endl;
      cout << "R1=" << values[1] << endl;
    }
    else {
      cerr << "Unable to read input registers !"  << endl;
      exit (EXIT_FAILURE);
    }
    mb.close();
  }
  else {
    cerr << "Unable to open MODBUS connection to " << port << endl;
    exit (EXIT_FAILURE);
  }

  return 0;
}
```

Enter the text of this program with your favorite text editor and save the file 
in `main.cpp`

To build, you must type the command:

    g++ -o read-input-registers main.cpp $(pkg-config --cflags --libs modbuspp)
    
You can then run it :

    ./read-input-registers 
    R0=9964
    R1=10029

With [Codelite](https://codelite.org/) it's easier and funny, right ? 

![Debugging with Codelite](https://raw.githubusercontent.com/epsilonrt/piduino/master/doc/images/codelite-2.png)

You will find several examples in the folder 
[/usr/share/doc/modbuspp/examples](https://github.com/epsilonrt/libmodbuspp/tree/master/examples)

## Documentation

The libmodbuspp-doc package provides documentation.

The classes provided by the library are documented by man pages, among them:

* The **Modbus_Master** page for the `Modbus::Master` class  
* The **Modbus_Slave** page for the `Modbus::Slave` class  
* The **Modbus_Server** page for the `Modbus::Server` class  
* The **Modbus_Router** page for the `Modbus::Router` class  
* The **Modbus_BufferedSlave** page for the `Modbus::BufferedSlave` class  
* The **Modbus_Data** page for the `Modbus::Data` class  
* The **Modbus_Request** page for the `Modbus::Request` class  
* The **Modbus_Response** page for the `Modbus::Response` class  
* The **Modbus_RtuLayer** page for the `Modbus::RtuLayer` class  
* The **Modbus_TcpLayer** page for the `Modbus::TcpLayer` class  
* The **Modbus_Timeout** page for the `Modbus::Timeout` class  

The complete API is documented in the folder `/usr/share/doc/modbuspp/api-manual`

## About Modbus

MODBUS is considered an application layer messaging protocol, providing 
Master/Slave communication between devices connected together through buses or 
networks. 
On the OSI model, MODBUS is positioned at level 7. MODBUS is intended to be a 
request/reply protocol and delivers services specified by function codes. 
The function codes of MODBUS are elements of MODBUS’ request/reply PDUs 
(Protocol Data Unit).

In order to build the MODBUS application data unit, the client must initiate a 
MODBUS transaction. It is the function which informs the server as to which type 
of action to perform. The format of a request initiated by a Master is 
established by the MODBUS application protocol. The function code field is then 
coded into one byte. Only codes within the range of 1 through 255 are 
considered valid, with 128-255 being reserved for exception responses. 
When the Master sends a message to the Slave, it is the function code field 
which informs the server of what type of action to perform.

To define multiple actions, some functions will have sub-function codes added to 
them. For instance, the Master is able to read the ON/OFF states of a group of 
discrete outputs or inputs. 
It could also read/write the data contents of a group of MODBUS registers. 
When the Master receives the Slave response, the function code field is used by 
the Slave to indicate either an error-free response or an exception response. 
The Slave echoes to the request of the initial function code in the case of a 
normal response.

## Making a release

1. Run the **Prepare release** workflow on GitHub. It tries the latest release of
   libmodbus with our patches. If it works, it opens a pull request that moves the
   submodule to it. If not, it opens an issue, and the recorded version, the last
   that worked, stays in use.
2. Merge `dev` into `master`, then push an annotated tag: `git tag -a vX.Y.Z`.

## License

libmodbuspp is published under the LGPL-2.1-or-later license. It includes
[libmodbus](https://libmodbus.org/), Copyright © Stéphane Raimbault, published
under the same license and modified by the patches of [patches/libmodbus](https://github.com/epsilonrt/libmodbuspp/tree/master/patches/libmodbus).
