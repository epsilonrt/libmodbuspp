# Patches applied to libmodbus

`3rdparty/libmodbus` is a submodule: the original library of Stéphane Raimbault.
Its commit is the last release known to work with these patches. CMake applies
them, in order, to a copy of the sources in the build directory. The submodule
itself is never modified, and the configuration stops if a patch does not apply.

libmodbus and these patches are published under the LGPL-2.1-or-later license.
