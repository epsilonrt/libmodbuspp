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

#include <cmath>
#include <cstdint>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>
#include <modbuspp/data.h>
#include <modbuspp/bufferedslave.h>

namespace Modbus {
  class Slave;
  class Device;
  class Master;
  class Server;
  class Router;

  // A mistake in a JSON file is refused with a std::invalid_argument exception,
  // whose message gives the place and the wrong value. Nothing is replaced by a
  // default value without a word.
  namespace Json {
    void setConfig (Slave * s, const nlohmann::json & config);
    void setConfig (BufferedSlave * s, const nlohmann::json & config);
    void setConfig (Device * s, const nlohmann::json & config);
    void setConfig (Master * s, const nlohmann::json & config);

    void setConfig (Server * s, const nlohmann::json & config);
    void setConfig (Router * s, const nlohmann::json & config);

    // Keys without any effect, e.g. misspelled. The config was accepted by setConfig().
    void checkDevice (const nlohmann::json & j, std::vector<std::string> known,
                      const std::string & place, std::vector<std::string> & warnings);
    void checkSlaves (const nlohmann::json & j, const std::string & place,
                      std::vector<std::string> & warnings);

    void writeBits (BufferedSlave * s, const nlohmann::json & block, int addr, int nmemb);
    void getBitValues (std::vector<uint8_t> & data, int nmemb, const nlohmann::json & values);
    void writeRegisters (BufferedSlave * s, const nlohmann::json & block, int addr);

    // -------------------------------------------------------------------------
    // Names of the values of each enumeration
    template <typename E> using Names = std::vector<std::pair<std::string, E>>;

    inline Names<Table> names (Table) {
      return { {"discrete-input", DiscreteInput}, {"coil", Coil},
        {"input-register", InputRegister}, {"holding-register", HoldingRegister}
      };
    }
    inline Names<Net> names (Net) {
      return { {"rtu", Rtu}, {"tcp", Tcp} };
    }
    inline Names<SerialMode> names (SerialMode) {
      return { {"rs232", Rs232}, {"rs485", Rs485} };
    }
    inline Names<SerialRts> names (SerialRts) {
      return { {"none", RtsNone}, {"up", RtsUp}, {"down", RtsDown} };
    }
    inline Names<DataEnum> names (DataEnum) {
      return { {"uint16", Uint16}, {"uint32", Uint32}, {"uint64", Uint64},
        {"int16", Int16}, {"int32", Int32}, {"int64", Int64},
        {"float", Float}, {"double", Double}, {"longdouble", LongDouble}
      };
    }
    inline Names<Endian> names (Endian) {
      return { {"abcd", EndianBigBig}, {"cdab", EndianBigLittle},
        {"badc", EndianLittleBig}, {"dcba", EndianLittleLittle}
      };
    }

    // -------------------------------------------------------------------------
    // read() converts a JSON value, or throws std::invalid_argument
    inline void read (const nlohmann::json & j, std::string & v) {

      if (! j.is_string()) {

        throw std::invalid_argument ("a string is expected");
      }
      v = j.get<std::string>();
    }

    inline void read (const nlohmann::json & j, bool & v) {

      if (! j.is_boolean()) {

        throw std::invalid_argument ("true or false is expected");
      }
      v = j.get<bool>();
    }

    template <typename E>
    typename std::enable_if<std::is_enum<E>::value>::type
    read (const nlohmann::json & j, E & v) {
      std::string expected;

      for (const auto & n : names (E())) {

        if (j.is_string() && j.get<std::string>() == n.first) {

          v = n.second;
          return;
        }
        expected += (expected.empty() ? "" : ", ") + n.first;
      }
      throw std::invalid_argument ("expected: " + expected);
    }

    // Integers: the numbers that T cannot hold are refused
    template <typename T>
    typename std::enable_if<std::is_integral<T>::value>::type
    read (const nlohmann::json & j, T & v) {
      const T min = std::numeric_limits<T>::lowest();
      const T max = (std::numeric_limits<T>::max)();
      bool ok = false;

      if (j.is_number_unsigned()) {
        const auto u = j.get<std::uint64_t>();

        ok = u <= static_cast<std::uint64_t> (max);
        v = static_cast<T> (u);
      }
      else if (j.is_number_integer()) { // negative, or it would be unsigned
        const auto i = j.get<std::int64_t>();

        ok = i < 0 ? std::is_signed<T>::value && i >= static_cast<std::int64_t> (min) :
             static_cast<std::uint64_t> (i) <= static_cast<std::uint64_t> (max);
        v = static_cast<T> (i);
      }
      else if (j.is_number_float()) { // 25.0 is an integer, but not 25.5
        const auto d = j.get<double>();

        ok = d >= static_cast<double> (min) &&
             d < std::ldexp (1.0, std::numeric_limits<T>::digits) && std::floor (d) == d;
        if (ok) {

          v = static_cast<T> (d);
        }
      }
      else if (j.is_boolean()) {

        ok = true;
        v = j.get<bool>() ? 1 : 0;
      }
      if (! ok) {
        std::ostringstream oss;

        oss << "an integer between " << +min << " and " << +max << " is expected";
        throw std::invalid_argument (oss.str());
      }
    }

    template <typename T>
    typename std::enable_if<std::is_floating_point<T>::value>::type
    read (const nlohmann::json & j, T & v) {

      if (! j.is_number()) {

        throw std::invalid_argument ("a number is expected");
      }
      const auto d = j.get<double>();
      // also for the platforms where long double is a double
      if (std::fabs (static_cast<long double> (d)) > (std::numeric_limits<T>::max)()) {

        throw std::invalid_argument ("too big for this data type");
      }
      v = static_cast<T> (d);
    }

    // -------------------------------------------------------------------------
    // Gives to v the value of a key. Returns false if this key does not exist.
    template <typename T>
    bool get (const nlohmann::json & j, const char * key, T & v) {
      const auto it = j.find (key);

      if (it == j.end()) {

        return false;
      }
      try {

        read (*it, v);
      }
      catch (const std::invalid_argument & e) {

        throw std::invalid_argument ("invalid value " + it->dump() + " for \"" + key + "\", " +
                                     e.what());
      }
      return true;
    }

    // -------------------------------------------------------------------------
    // Returns the value of a mandatory key
    template <typename T>
    T get (const nlohmann::json & j, const char * key) {
      T v = T();

      if (! get (j, key, v)) {

        throw std::invalid_argument ("\"" + std::string (key) + "\" is missing");
      }
      return v;
    }

    // -------------------------------------------------------------------------
    // Calls f for each element of the array of a key, if this key exists.
    // The place of the element is added to the error messages.
    template <typename F>
    void forEach (const nlohmann::json & j, const char * key, F f) {
      const auto it = j.find (key);

      if (it == j.end()) {

        return;
      }
      if (! it->is_array()) {

        throw std::invalid_argument ("\"" + std::string (key) + "\" must be an array");
      }
      for (std::size_t i = 0; i < it->size(); i++) {

        try {

          f ((*it) [i]);
        }
        catch (const std::invalid_argument & e) {

          throw std::invalid_argument (std::string (key) + "[" + std::to_string (i) + "]: " +
                                       e.what());
        }
      }
    }

    //--------------------------------------------------------------------------
    // A value of a block of registers: a number, or a string for the hexadecimal ones
    template <typename T>
    T dataValue (const nlohmann::json & j) {
      T v = T();

      if (j.is_string()) {
        const auto str = j.get<std::string>();

        try {

          strToT (v, str);
        }
        catch (const std::logic_error &) { // std::invalid_argument, std::out_of_range

          throw std::invalid_argument ("invalid value " + j.dump() + " for this data type");
        }
      }
      else {

        try {

          read (j, v);
        }
        catch (const std::invalid_argument & e) {

          throw std::invalid_argument ("invalid value " + j.dump() + ", " + e.what());
        }
      }
      return v;
    }

    //--------------------------------------------------------------------------
    template <typename T>
    void writeRegisters (BufferedSlave * s, const nlohmann::json & block, int addr) {
      const auto table = get<Table> (block, "table");
      Endian endian = EndianBig;
      std::vector<uint16_t> regs;

      get (block, "endian", endian);
      forEach (block, "values", [&] (const nlohmann::json & j) {
        Data<T> d (dataValue<T> (j));

        d.setEndianness (endian);
        for (const auto & r : d.registers()) {

          regs.push_back (r);
        }
      });
      if (! regs.empty()) {
        const int nb = static_cast<int> (regs.size());

        if ( (table == HoldingRegister ? s->writeRegisters (addr, regs.data(), nb) :
              s->writeInputRegisters (addr, regs.data(), nb)) != nb) {

          throw std::invalid_argument ("the block is too small for its \"values\"");
        }
      }
    }
  }
}

/* ========================================================================== */
