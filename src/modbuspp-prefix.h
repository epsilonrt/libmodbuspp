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
/*
 * Names of the libmodbus included in libmodbuspp. Without them, a program linked
 * with our static library and with another libmodbus would mix the two. Included
 * first by the sources of both libraries, never installed.
 *
 * .github/scripts/check-prefix gives the lines missing for a new libmodbus.
 */
#ifndef MODBUSPP_PREFIX_H
#define MODBUSPP_PREFIX_H

#define _error_print                     modbuspp__error_print
#define _modbus_init_common              modbuspp__modbus_init_common
#define _modbus_receive_msg              modbuspp__modbus_receive_msg
#define _modbus_rtu_backend              modbuspp__modbus_rtu_backend
#define _modbus_rtu_get_turnaround_delay modbuspp__modbus_rtu_get_turnaround_delay
#define _modbus_tcp_backend              modbuspp__modbus_tcp_backend
#define _modbus_tcp_pi_backend           modbuspp__modbus_tcp_pi_backend
#define libmodbus_version_major          modbuspp_libmodbus_version_major
#define libmodbus_version_micro          modbuspp_libmodbus_version_micro
#define libmodbus_version_minor          modbuspp_libmodbus_version_minor
#define modbus_close                     modbuspp_modbus_close
#define modbus_connect                   modbuspp_modbus_connect
#define modbus_disable_quirks            modbuspp_modbus_disable_quirks
#define modbus_enable_quirks             modbuspp_modbus_enable_quirks
#define modbus_flush                     modbuspp_modbus_flush
#define modbus_free                      modbuspp_modbus_free
#define modbus_get_byte_from_bits        modbuspp_modbus_get_byte_from_bits
#define modbus_get_byte_timeout          modbuspp_modbus_get_byte_timeout
#define modbus_get_float                 modbuspp_modbus_get_float
#define modbus_get_float_abcd            modbuspp_modbus_get_float_abcd
#define modbus_get_float_badc            modbuspp_modbus_get_float_badc
#define modbus_get_float_cdab            modbuspp_modbus_get_float_cdab
#define modbus_get_float_dcba            modbuspp_modbus_get_float_dcba
#define modbus_get_header_length         modbuspp_modbus_get_header_length
#define modbus_get_indication_timeout    modbuspp_modbus_get_indication_timeout
#define modbus_get_response_timeout      modbuspp_modbus_get_response_timeout
#define modbus_get_slave                 modbuspp_modbus_get_slave
#define modbus_get_socket                modbuspp_modbus_get_socket
#define modbus_mapping_free              modbuspp_modbus_mapping_free
#define modbus_mapping_new               modbuspp_modbus_mapping_new
#define modbus_mapping_new_start_address modbuspp_modbus_mapping_new_start_address
#define modbus_mask_write_register       modbuspp_modbus_mask_write_register
#define modbus_new_rtu                   modbuspp_modbus_new_rtu
#define modbus_new_tcp                   modbuspp_modbus_new_tcp
#define modbus_new_tcp_pi                modbuspp_modbus_new_tcp_pi
#define modbus_proxy                     modbuspp_modbus_proxy
#define modbus_read_bits                 modbuspp_modbus_read_bits
#define modbus_read_input_bits           modbuspp_modbus_read_input_bits
#define modbus_read_input_registers      modbuspp_modbus_read_input_registers
#define modbus_read_registers            modbuspp_modbus_read_registers
#define modbus_receive                   modbuspp_modbus_receive
#define modbus_receive_confirmation      modbuspp_modbus_receive_confirmation
#define modbus_reply                     modbuspp_modbus_reply
#define modbus_reply_exception           modbuspp_modbus_reply_exception
#define modbus_report_slave_id           modbuspp_modbus_report_slave_id
#define modbus_rtu_get_rts               modbuspp_modbus_rtu_get_rts
#define modbus_rtu_get_rts_delay         modbuspp_modbus_rtu_get_rts_delay
#define modbus_rtu_get_serial_mode       modbuspp_modbus_rtu_get_serial_mode
#define modbus_rtu_set_accepted_slaves   modbuspp_modbus_rtu_set_accepted_slaves
#define modbus_rtu_set_custom_rts        modbuspp_modbus_rtu_set_custom_rts
#define modbus_rtu_set_rts               modbuspp_modbus_rtu_set_rts
#define modbus_rtu_set_rts_delay         modbuspp_modbus_rtu_set_rts_delay
#define modbus_rtu_set_serial_mode       modbuspp_modbus_rtu_set_serial_mode
#define modbus_send_raw_request          modbuspp_modbus_send_raw_request
#define modbus_send_raw_request_tid      modbuspp_modbus_send_raw_request_tid
#define modbus_set_bits_from_byte        modbuspp_modbus_set_bits_from_byte
#define modbus_set_bits_from_bytes       modbuspp_modbus_set_bits_from_bytes
#define modbus_set_byte_timeout          modbuspp_modbus_set_byte_timeout
#define modbus_set_debug                 modbuspp_modbus_set_debug
#define modbus_set_error_recovery        modbuspp_modbus_set_error_recovery
#define modbus_set_float                 modbuspp_modbus_set_float
#define modbus_set_float_abcd            modbuspp_modbus_set_float_abcd
#define modbus_set_float_badc            modbuspp_modbus_set_float_badc
#define modbus_set_float_cdab            modbuspp_modbus_set_float_cdab
#define modbus_set_float_dcba            modbuspp_modbus_set_float_dcba
#define modbus_set_indication_timeout    modbuspp_modbus_set_indication_timeout
#define modbus_set_response_timeout      modbuspp_modbus_set_response_timeout
#define modbus_set_slave                 modbuspp_modbus_set_slave
#define modbus_set_socket                modbuspp_modbus_set_socket
#define modbus_strerror                  modbuspp_modbus_strerror
#define modbus_tcp_accept                modbuspp_modbus_tcp_accept
#define modbus_tcp_listen                modbuspp_modbus_tcp_listen
#define modbus_tcp_pi_accept             modbuspp_modbus_tcp_pi_accept
#define modbus_tcp_pi_listen             modbuspp_modbus_tcp_pi_listen
#define modbus_write_and_read_registers  modbuspp_modbus_write_and_read_registers
#define modbus_write_bit                 modbuspp_modbus_write_bit
#define modbus_write_bits                modbuspp_modbus_write_bits
#define modbus_write_register            modbuspp_modbus_write_register
#define modbus_write_registers           modbuspp_modbus_write_registers

/* Defined by libmodbus if the system does not have it */
#ifndef HAVE_STRLCPY
#define strlcpy                          modbuspp_strlcpy
#endif

/* The messages of libmodbus go to our trace functions, see trace.cpp. The headers that
 * declare the original functions are included before. The macros have parameters, so that
 * the attribute format(printf, 1, 2) of other headers does not change. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif
int modbuspp_trace_printf (const char * format, ...);
int modbuspp_trace_fprintf (FILE * stream, const char * format, ...);
int modbuspp_trace_vfprintf (FILE * stream, const char * format, va_list args);
void modbuspp_trace_perror (const char * what);

#ifdef __cplusplus
}
#else
#undef printf
#undef fprintf
#undef vfprintf
#undef perror
#define printf(...)   modbuspp_trace_printf (__VA_ARGS__)
#define fprintf(...)  modbuspp_trace_fprintf (__VA_ARGS__)
#define vfprintf(...) modbuspp_trace_vfprintf (__VA_ARGS__)
#define perror(s)     modbuspp_trace_perror (s)
#endif

#endif /* MODBUSPP_PREFIX_H */
