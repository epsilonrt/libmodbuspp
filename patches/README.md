# Patches applied to libmodbus

`3rdparty/libmodbus` is a submodule: the original library of Stéphane Raimbault.
Its commit is the last release known to work with these patches. CMake applies
them, in order, to a copy of the sources in the build directory. The submodule
itself is never modified, and the configuration stops if a patch does not apply.

libmodbus and these patches are published under the LGPL-2.1-or-later license.

| Patch | Origin | Why |
|---|---|---|
| 0001 | [#523](https://github.com/stephane/libmodbus/pull/523) | RTU servers with several slaves, routers: list of accepted addresses |
| 0002 | libmodbuspp | build without a DLL with MSVC |
| 0003 | [#866](https://github.com/stephane/libmodbus/pull/866), by StalderT | TCP on Windows |
| 0004 | [#891](https://github.com/stephane/libmodbus/pull/891), by StalderT | RTU on Windows |
| 0005 | libmodbuspp | RTU servers on a line shared with other slaves |
| 0006 | libmodbuspp | silence required between two RTU frames |
| 0007 | libmodbuspp | RTU servers on Windows: stop, and detect the loss of the port |
| 0008 | libmodbuspp | error codes of a Windows serial port |
| 0009 | libmodbuspp | link recovery of a master whose serial port was unplugged |
| 0010 | libmodbuspp | bytes received on a serial port before its opening: discarded |
| 0011 | libmodbuspp | TCP servers: no pause of 0.5 s for all the clients before an exception |
| 0012 | libmodbuspp | RTU masters: a response received after the timeout is discarded, not taken for that of the next request |
| 0013 | libmodbuspp | RTU masters: a broadcast request succeeds without waiting for a response |
| 0014 | libmodbuspp | silence between two RTU frames computed with 11 bits per character at least, even with 8N1 |
| 0015 | libmodbuspp | a baud rate that the serial port cannot use is refused: the driver silently used another one |
| 0016 | libmodbuspp | the reason of a failed TCP connection: unknown host, timeout, unreachable network... instead of "Connection refused" |
| 0017 | libmodbuspp | RTS mode chosen before the opening of the port, or port opened again by the link recovery |
| 0018 | libmodbuspp | TCP masters: after a response received too late, all the next requests failed |
| 0019 | libmodbuspp | build with musl, the C library of Alpine Linux |
| 0020 | libmodbuspp | RS485 mode of the serial driver chosen before the opening of the port, or port opened again by the link recovery |
| 0021 | libmodbuspp | TCP servers on Windows: a second program can no longer listen to the same port |
| 0022 | libmodbuspp | TCP servers on all the addresses (`*`) on Windows: IPv4 clients were refused |

When a new version of libmodbus contains one of these changes, the patch no longer
applies: remove it.
