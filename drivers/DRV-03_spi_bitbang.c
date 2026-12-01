/*
 * DRV-03: SPI - bit-banged master, all 4 modes, against a simulated slave
 *
 * INTERVIEW QUESTION
 *   "Your MCU has no free SPI peripheral, so bit-bang an SPI master with GPIOs:
 *    spi_transfer(byte) sends one byte and returns the byte received at the same
 *    time. Support all four modes. What do CPOL and CPHA mean, and which edge does
 *    each side sample on? Compare SPI with I2C and UART."
 *
 * WHY THIS PROBLEM / WHAT IT SOLVES
 *   SPI = full duplex: each clock shifts one bit OUT on MOSI and one bit IN on MISO.
 *   Both sides must agree on WHEN data changes and WHEN it is read, or every bit
 *   is off by half a clock:
 *     CPOL: idle clock level (0 low, 1 high)
 *     CPHA: 0 = sample on the FIRST (leading) edge, 1 = sample on the SECOND (trailing) edge
 *           The other edge is used to put the next bit on the line.
 *     Mode = CPOL*2 + CPHA. Mode 0 (CPOL0,CPHA0) is the most common. MSB first
 *     usually. CS is active low.
 *   CPHA = 0 has a catch: the first bit must already be on the line BEFORE the first
 *   edge, so the slave presents it as soon as CS goes low (see spi_begin).
 *   Interview: SPI vs I2C vs UART - SPI fastest, no addressing (one CS per slave),
 *   no ACK, 4 wires; I2C 2 wires, addressed, ACK, slower; UART async, no clock.
 */

/**
 * Limitations and how they are worked around
 * 1. Speed and jitter:
 *      Bit-banging is limited by GPIO toggle speed and gets interrupted by ISRs -
 *      the clock stretches, which SPI tolerates (it is synchronous), but throughput
 *      drops. Use the SPI peripheral + DMA for real data rates.
 * 2. No delay between edges here:
 *      Real code must respect the slave's max clock and setup/hold times (a few
 *      NOPs or a timer between edges).
 * 3. No error detection:
 *      SPI has no ACK - a missing slave just returns 0xFF or 0x00. Read a known
 *      ID register at startup, or add a CRC to the protocol.
 * 4. Only one slave and 8-bit frames:
 *      Several slaves need one CS line each (or a daisy chain); some devices use
 *      16-bit or 9-bit frames.
 */
#include <stdio.h>
#include <stdint.h>

static int SCK;                             /* the four wires */
static int MOSI;
static int MISO;
static int CS = 1;                          /* active low: 1 = not selected */
static int cpol;                            /* current mode bits */
static int cpha;

/* --- simulated slave: echoes previous byte, shifts on the opposite edge --- */
static uint8_t slave_tx = 0xA5;             /* byte the slave sends */
static uint8_t slave_rx;                    /* byte the slave received */
static uint8_t slave_bits;
static int prev_sck;

static void slave_on_edge(void)
{
    int leading = (SCK != cpol);            /* edge away from idle level */
    int sample_edge = cpha ? !leading : leading;

    if (CS)                                 /* not selected: ignore the clock */
    {
        return;
    }
    if (SCK == prev_sck)                    /* no edge */
    {
        return;
    }
    prev_sck = SCK;
    if (sample_edge)                        /* read MOSI */
    {
        slave_rx = (uint8_t)((slave_rx << 1) | MOSI);
        if (++slave_bits == 8)
        {
            slave_bits = 0;
        }
    }
    else                                    /* change MISO */
    {
        MISO = (slave_tx >> 7) & 1;         /* present next bit */
        slave_tx <<= 1;
    }
}

static void set_sck(int v)
{
    SCK = v;
    slave_on_edge();
}

static void spi_begin(int mode)
{
    cpol = (mode >> 1) & 1;
    cpha = mode & 1;
    SCK = prev_sck = cpol;                  /* clock starts at its idle level */
    CS = 0;                                 /* select slave */
    if (!cpha)                              /* CPHA0: data valid before 1st edge */
    {
        MISO = (slave_tx >> 7) & 1;
        slave_tx <<= 1;
    }
}

static void spi_end(void)
{
    CS = 1;
}

uint8_t spi_transfer(uint8_t out)
{
    uint8_t in = 0;
    int i;

    for (i = 7; i >= 0; i--)                /* MSB first */
    {
        if (!cpha)                          /* setup, then sample on leading edge */
        {
            MOSI = (out >> i) & 1;
            set_sck(!cpol);                 /* leading edge: both sides sample */
            in = (uint8_t)((in << 1) | MISO);
            set_sck(cpol);                  /* trailing edge: slave shifts */
        }
        else                                /* shift on leading, sample on trailing */
        {
            set_sck(!cpol);                 /* leading edge: both sides shift */
            MOSI = (out >> i) & 1;
            set_sck(cpol);                  /* trailing edge: both sides sample */
            in = (uint8_t)((in << 1) | MISO);
        }
    }
    return in;
}

int main(void)
{
    int mode;

    for (mode = 0; mode < 4; mode++)
    {
        uint8_t got;

        slave_tx = 0xA5;                    /* reset the slave for each mode */
        slave_rx = 0;
        slave_bits = 0;
        spi_begin(mode);
        if (cpha)
        {
            MISO = 0;
        }
        got = spi_transfer(0x3C);
        spi_end();
        printf("mode %d (CPOL=%d CPHA=%d): master sent 0x3C, slave got 0x%02X | slave sent 0xA5, master got 0x%02X %s\n",
               mode, cpol, cpha, slave_rx, got, (slave_rx == 0x3C && got == 0xA5) ? "PASS" : "FAIL");
    }
    return 0;
}
