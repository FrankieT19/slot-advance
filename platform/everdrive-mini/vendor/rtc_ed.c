/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Reloj S-3511 del cartucho por GPIO. Protocolo tomado de pokeemerald
 * (src/siirtc.c), la referencia más usada: los comandos se envían MSB
 * primero y los datos LSB primero; la fecha va en BCD. */
#include "rtc.h"
#include "cart/cart.h"

#define GP_DATA (*(volatile unsigned short *)0x080000C4)
#define GP_DIR  (*(volatile unsigned short *)0x080000C6)
#define GP_READ (*(volatile unsigned short *)0x080000C8)

#define SCK 1
#define SIO 2
#define CS  4

#define CMD_STATUS   (0x60 | (1 << 1))
#define CMD_DATETIME (0x60 | (2 << 1))
#define RD 1

static void wr_bits(unsigned char v, int msb_first)
{
    for (int i = 0; i < 8; i++) {
        unsigned b = msb_first ? (v >> (7 - i)) & 1 : (v >> i) & 1;
        for (int k = 0; k < 5; k++) GP_DATA = (unsigned short)((b << 1) | CS);    /* retardo */
        GP_DATA = (unsigned short)((b << 1) | CS | SCK);
    }
}

static unsigned char rd_byte(void)
{
    unsigned char v = 0;
    for (int i = 0; i < 8; i++) {
        for (int k = 0; k < 5; k++) GP_DATA = CS;
        GP_DATA = CS | SCK;
        v = (unsigned char)((v >> 1) | (((GP_DATA & SIO) >> 1) << 7));
    }
    return v;
}

static void begin(void)
{
    cart_set_rtc(1);                  /* el cartucho expone los puertos GPIO */
    GP_READ = 1;
    GP_DATA = SCK;
    GP_DATA = SCK | CS;
    GP_DIR  = SCK | SIO | CS;         /* todo salida */
}

static void end(void) { GP_DATA = SCK; GP_DATA = SCK; }

static int bcd(unsigned char v)  { return (v >> 4) * 10 + (v & 15); }
static unsigned char tobcd(int v) { return (unsigned char)(((v / 10) << 4) | (v % 10)); }

int rtc_read(rtc_t *t)
{
    unsigned char r[7];
    begin();
    wr_bits(CMD_DATETIME | RD, 1);
    GP_DIR = SCK | CS;                /* SIO a entrada */
    for (int i = 0; i < 7; i++) r[i] = rd_byte();
    end();
    t->year = (unsigned char)bcd(r[0]);
    t->month = (unsigned char)bcd(r[1] & 0x1F);
    t->day = (unsigned char)bcd(r[2] & 0x3F);
    t->wday = (unsigned char)(r[3] & 7);
    t->hour = (unsigned char)bcd(r[4] & 0x3F);
    t->min = (unsigned char)bcd(r[5] & 0x7F);
    t->sec = (unsigned char)bcd(r[6] & 0x7F);
    /* Sin reloj el bus devuelve todo a 1 (0xFF): mes/día fuera de rango. */
    return t->month >= 1 && t->month <= 12 && t->day >= 1 && t->day <= 31 &&
           t->hour < 24 && t->min < 60;
}

int rtc_write(const rtc_t *t)
{
    begin();
    wr_bits(CMD_STATUS, 1);           /* estado: modo 24 horas */
    wr_bits(0x40, 0);
    end();
    begin();
    wr_bits(CMD_DATETIME, 1);
    wr_bits(tobcd(t->year), 0);
    wr_bits(tobcd(t->month), 0);
    wr_bits(tobcd(t->day), 0);
    wr_bits((unsigned char)rtc_weekday(t->year, t->month, t->day), 0);
    wr_bits(tobcd(t->hour), 0);
    wr_bits(tobcd(t->min), 0);
    wr_bits(tobcd(t->sec), 0);
    end();
    rtc_t back;
    return rtc_read(&back) && back.hour == t->hour && back.min == t->min && back.day == t->day;
}
