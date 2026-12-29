/* Uses the original libmodbus.
   This test code is in the public domain. */
#include <errno.h>
#include <stdlib.h>
#include <modbus.h>

/* Returns 0 if it works. */
int originalLocal(void)
{
    uint32_t sec = 0, usec = 0;
    modbus_t *ctx = modbus_new_tcp("127.0.0.1", 1502);
    int ok = ctx != NULL && modbus_set_response_timeout(ctx, 3, 1000) == 0 &&
             modbus_get_response_timeout(ctx, &sec, &usec) == 0 && sec == 3 &&
             usec == 1000;

    modbus_free(ctx);
    return ok ? 0 : -1;
}

/* Reads the register 1 of a slave, returns -1 if it fails */
int originalRead(int port)
{
    uint16_t value = 0;
    int rc = -1;
    modbus_t *ctx = modbus_new_tcp("127.0.0.1", port);

    if (ctx != NULL && modbus_set_slave(ctx, 1) == 0 && modbus_connect(ctx) == 0 &&
        modbus_read_registers(ctx, 0, 1, &value) == 1) {
        rc = value;
    }
    modbus_close(ctx);
    modbus_free(ctx);
    return rc;
}
