/* Copyright © 2018-2026 Pascal JEAN, All rights reserved.
 * This file is part of the libmodbuspp Library.
 *
 * The libmodbuspp Library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * The libmodbuspp Library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with the libmodbuspp Library; if not, see <http://www.gnu.org/licenses/>.
 */
#pragma once

#ifndef __DOXYGEN__

#include <cstddef>
#include <cstdint>
#include <algorithm>  // std::swap until C++11
#include <utility>    // std::swap since C++11

// Do not use __BYTE_ORDER: it is only defined by the C library of Linux
#if (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__) || defined(__BIG_ENDIAN__)
#define MODBUSPP_BIG_ENDIAN 1
#else
#define MODBUSPP_BIG_ENDIAN 0
#endif

/*
 * reverse the order of the bytes
 */
template <typename T>
T swapBytes (T input) { // swap bytes
  uint8_t * ptr = reinterpret_cast<uint8_t*> (&input);

  for (std::size_t i = 0; i < sizeof (T) / 2; ++i) {

    std::swap (ptr[i], ptr[ sizeof (T) - 1 - i ]);
  }
  return input;
}

/*
 * reverse the order of the 16-bit words
 */
template <typename T>
T swapWords (T input) { // swap words
  // By bytes: an access to input as uint16_t is undefined, and wrong with GCC -O2
  uint8_t * ptr = reinterpret_cast<uint8_t*> (&input);
  const std::size_t nb = sizeof (T) / 2;

  for (std::size_t i = 0; i < nb / 2; ++i) {

    std::swap (ptr[2 * i], ptr[2 * (nb - 1 - i)]);
    std::swap (ptr[2 * i + 1], ptr[2 * (nb - 1 - i) + 1]);
  }
  return input;
}

/*
 * reverse the byte order of each 16-bit word.
 */
template <typename T>
T swapBytesInWords (T input) { // swap bytes in each words
  // By bytes: an access to input as uint16_t is undefined, and wrong with GCC -O2
  uint8_t * ptr = reinterpret_cast<uint8_t*> (&input);

  for (std::size_t i = 0; i < sizeof (T) / 2; ++i) {

    std::swap (ptr[2 * i], ptr[2 * i + 1]);
  }
  return input;
}

/*
 * converts the input from host byte order to network byte order. 
 */
template <typename T>
T hton (T input) {
#if ! MODBUSPP_BIG_ENDIAN
  return swapBytes (input);
#else
  return input;
#endif
}

/*
 * converts the input from host byte network to host byte order. 
 */
template <typename T>
T ntoh (T input) {
#if ! MODBUSPP_BIG_ENDIAN
  return swapBytes (input);
#else
  return input;
#endif
}
#endif /* __DOXYGEN__ not defined */
/* ========================================================================== */
