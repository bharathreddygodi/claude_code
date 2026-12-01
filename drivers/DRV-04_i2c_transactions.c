/*
 * DRV-04: I2C master driver - register read/write against a simulated sensor
 *
 * INTERVIEW QUESTION
 *   "Write i2c_write_reg(addr, reg, data, n) and i2c_read_reg(addr, reg, data, n)
 *    for a sensor at address 0x48. Draw what the bytes look like on the bus for
 *    each. Why does a register read need a repeated START? Why does the master
 *    NACK the last byte? What happens if the device is not there?"
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   Most sensors (IMU, temperature, EEPROM, PMIC) are I2C devices with a small
 *   register file, and every driver for them is built on these two functions.
 *   Bus facts: 2 open-drain wires (SDA, SCL) + pull-up resistors, 7-bit address,
 *     START (SDA falls while SCL high), STOP (SDA rises while SCL high),
 *     every byte is followed by an ACK (0) / NACK (1) from the receiver,
 *     repeated START (Sr) switches direction without releasing the bus.
 *   Write reg : S [addr|W] A [reg] A [data] A P
 *   Read reg  : S [addr|W] A [reg] A Sr [addr|R] A [data] NA P   (master NACKs the last byte)
 *     - the register number must be WRITTEN first, then we turn around and READ;
 *       Sr keeps the bus so no other master can sneak in between
 *     - NACK on the last byte tells the slave "stop sending", so it releases SDA
 *       and the master can generate STOP
 *   Errors to handle: NACK on address (device absent), bus stuck low (clock out 9 pulses),
 *   clock stretching timeout.
 *
 * This program prints the frames as they'd appear on a logic analyser.
 */

/**
 * Limitations and how they are worked around
 * 1. Only the address NACK is checked:
 *      A real driver also checks the ACK after the register and every data byte
 *      (the device may reject a read-only register).
 * 2. No timeouts in this simulation:
 *      Real hardware: every wait for a status flag needs a timeout, and a slave
 *      holding SCL low (clock stretching) must be bounded too.
 * 3. Bus stuck low after a reset mid-transfer:
 *      The slave still drives SDA. Recovery: toggle SCL up to 9 times until SDA
 *      is released, then send STOP.
 * 4. Blocking calls:
 *      Polled I2C at 100 kHz takes ~0.1 ms per byte; use interrupt/DMA-driven
 *      transfers in a busy system, and a mutex if several tasks share the bus.
 * 5. Register auto-increment and 16-bit register addresses differ per device -
 *      read the datasheet.
 */
#include <stdio.h>
#include <stdint.h>

#define SENSOR_ADDR 0x48

/* --- simulated slave with a register file --- */
static uint8_t regs[16] = {[0x0F] = 0xA1};  /* WHO_AM_I = 0xA1 */
static uint8_t reg_ptr;                     /* slave's internal register pointer */
static int addressed;                       /* 1 = the address byte matched us */
static int rw;                              /* 0 = write, 1 = read */
static int byte_idx;                        /* byte position in this frame; -1 = repeated START next, -2 = idle */
static char trace[256];                     /* logic-analyser style log */
static int tlen;

static void tr(const char *s)               /* append to trace */
{
    while (*s)
    {
        trace[tlen++] = *s++;
    }
    trace[tlen] = 0;
}

static void bus_start(void)
{
    tr(byte_idx == -1 ? "Sr " : "S ");
    byte_idx = 0;
    addressed = 0;
}

static void bus_stop(void)
{
    tr("P");
    byte_idx = -2;
}

/* returns 0 = ACK, 1 = NACK */
static int bus_write(uint8_t b)
{
    char s[16];
    int ack;

    if (byte_idx == 0)                      /* first byte after START = address + R/W bit */
    {
        addressed = ((b >> 1) == SENSOR_ADDR);
        rw = b & 1;
        ack = addressed ? 0 : 1;            /* nobody answers a wrong address */
        snprintf(s, sizeof s, "[%02X|%c] %s ", b >> 1, rw ? 'R' : 'W', ack ? "NA" : "A");
    }
    else
    {
        if (byte_idx == 1)                  /* first data byte = register address */
        {
            reg_ptr = b & 0x0F;
        }
        else                                /* auto-increment */
        {
            regs[reg_ptr++ & 0x0F] = b;
        }
        ack = 0;
        snprintf(s, sizeof s, "[%02X] A ", b);
    }
    byte_idx++;
    tr(s);
    return ack;
}

/* master reads one byte and answers ACK (more please) or NACK (last one) */
static uint8_t bus_read(int send_ack)
{
    char s[16];
    uint8_t v = regs[reg_ptr++ & 0x0F];

    snprintf(s, sizeof s, "[%02X] %s ", v, send_ack ? "A" : "NA");
    tr(s);
    return v;
}

/* --- master driver API --- */
int i2c_write_reg(uint8_t addr, uint8_t reg, const uint8_t *data, int n)
{
    int i;

    tlen = 0;
    byte_idx = -2;
    bus_start();
    if (bus_write((uint8_t)(addr << 1)))    /* device absent */
    {
        bus_stop();
        return -1;
    }
    bus_write(reg);                         /* which register */
    for (i = 0; i < n; i++)
    {
        bus_write(data[i]);                 /* data, slave auto-increments */
    }
    bus_stop();
    return 0;
}

int i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *data, int n)
{
    int i;

    tlen = 0;
    byte_idx = -2;
    bus_start();
    if (bus_write((uint8_t)(addr << 1)))    /* write phase: set the register pointer */
    {
        bus_stop();
        return -1;
    }
    bus_write(reg);
    byte_idx = -1;                          /* repeated start */
    bus_start();
    bus_write((uint8_t)(addr << 1 | 1));    /* read phase */
    for (i = 0; i < n; i++)
    {
        data[i] = bus_read(i < n - 1);      /* NACK the last byte */
    }
    bus_stop();
    return 0;
}

int main(void)
{
    uint8_t buf[3];
    uint8_t cfg[2] = {0x60, 0x0A};
    int rc;

    rc = i2c_read_reg(SENSOR_ADDR, 0x0F, buf, 1);
    printf("read WHO_AM_I : rc=%d val=0x%02X\n  bus: %s\n", rc, buf[0], trace);

    rc = i2c_write_reg(SENSOR_ADDR, 0x01, cfg, 2);
    printf("write 2 bytes : rc=%d\n  bus: %s\n", rc, trace);

    rc = i2c_read_reg(SENSOR_ADDR, 0x01, buf, 2);
    printf("read back     : rc=%d 0x%02X 0x%02X\n  bus: %s\n", rc, buf[0], buf[1], trace);

    rc = i2c_read_reg(0x50, 0x00, buf, 1);
    printf("wrong address : rc=%d (NACK -> device not present)\n  bus: %s\n", rc, trace);
    return 0;
}
