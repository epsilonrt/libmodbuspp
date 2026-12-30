# How to build this example ?

Install libmodbuspp, then, in a copy of this folder:

		cmake -S . -B build
		cmake --build build

It works on Linux, macOS and Windows™. The program is in the `build` folder.

On Linux and macOS, you can also compile it directly:

		g++ -std=c++11 -o callback-server-json main.cpp $(pkg-config --cflags --libs modbuspp)

[Codelite](https://codelite.org) users will find a project in this folder.

