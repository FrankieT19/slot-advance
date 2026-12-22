/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Hechos del hardware (docs/HARDWARE-EVERDRIVE.md) y el acceso de bajo nivel
 * que comparten cart_io.c y cart_sd.c. Privado de la capa. */
#ifndef CART_HW_H
#define CART_HW_H
#include <stdint.h>

/* §1: ventana de registros; el registro n en base + 2n, accesos de 16 bits. */
#define CART_REGS      0x09FC0000u
#define R_CONFIG       0x00
#define R_STATUS       0x01
#define R_SD_CMD       0x08
#define R_SD_DAT       0x09
#define R_SD_CFG       0x0A        /* escribir: modo; leer: byte de CMD sin reloj */
#define R_SD_CRC       0x0B
#define R_KEY          0x5A
#define KEY_UNLOCK     0x00A5

#define CF_REGS        0x0001
#define CF_PSRAM       0x0002
#define CF_PSRAM_WE    0x0004
#define CF_SAVE_MASK   0x0070
#define CF_BANK_SHIFT  7
#define CF_BANK_MASK   0x0180
#define CF_RTC         0x0200
#define CF_ROM_HI      0x0400   /* 0x08000000 muestra los 16 MB altos de la PSRAM */
#define CF_BIG_ROM     0x0800

#define ST_BUSY        0x0001
#define ST_EXPIRED     0x0002

/* SD_CFG: bit 0 reloj rápido; bits 1-2 ciclos por acceso; 3 y 4, el token. */
#define SC_FAST        0x01
#define SC_CLK_MASK    0x06
#define SC_CLK1        0x00
#define SC_CLK2        0x02
#define SC_CLK4        0x04
#define SC_CLK8        0x06
#define SC_TOKEN       0x08
#define SC_TOKEN_NEW   0x10

#define EEP_WINDOW     0x09FE0000u
#define SAVE_WINDOW    0x0E000000u

#ifdef CART_SIM                           /* tools/sdsimtest.c: registros de una SD simulada */
void sim_reg_put(unsigned r, unsigned v);
unsigned sim_reg_get(unsigned r);
volatile uint16_t *sim_reg_addr(unsigned r);
static inline void reg_put(unsigned r, unsigned v) { sim_reg_put(r, v); }
static inline unsigned reg_get(unsigned r) { return sim_reg_get(r); }
static inline volatile uint16_t *reg_addr(unsigned r) { return sim_reg_addr(r); }
#else
static inline void reg_put(unsigned r, unsigned v) { *(volatile uint16_t *)(CART_REGS + (r << 1)) = (uint16_t)v; }
static inline unsigned reg_get(unsigned r) { return *(volatile uint16_t *)(CART_REGS + (r << 1)); }
static inline volatile uint16_t *reg_addr(unsigned r) { return (volatile uint16_t *)(CART_REGS + (r << 1)); }
#endif

/* Reloj de las esperas de la SD: TM0+TM1 en cascada, 16 384 tics por segundo,
 * que bt_start pone en marcha al arrancar (boottime_ed.c). Una tarjeta puede
 * tardar en grabar un bloque bastante más que unas pocas vueltas de bucle (la
 * especificación admite hasta 250 ms, 500 en las SDXC, y en la consola se midió
 * una escritura de 662 ms): la espera se mide en tiempo. Si el reloj no corre,
 * para el tope de vueltas. */
#define SD_TICKS_PER_S 16384u
#define SD_BUSY_TICKS  SD_TICKS_PER_S     /* 1 s */
#define SD_BUSY_SPINS  0x400000u
#ifdef CART_SIM
unsigned sim_ticks(void);
static inline uint32_t sd_ticks(void) { return sim_ticks(); }
#else
static inline uint32_t sd_ticks(void)
{
    volatile uint16_t *tm = (volatile uint16_t *)0x04000108;   /* TM0 dato, TM0 ctl, TM1 dato */
    uint16_t h, l;
    do { h = tm[2]; l = tm[0]; } while (h != tm[2]);
    return (uint32_t)h << 16 | l;
}
#endif

/* DMA del GBA (GBATEK): SAD, DAD y CNT de 32 bits (cuenta | control << 16). */
#define DMA1_REGS      0x040000BCu
#define DMA3_REGS      0x040000D4u
#define DMA_GO         0x8000u
#define DMA_DST_FIXED  0x0040u
#define DMA_SRC_FIXED  0x0100u

/* Bus de la SD: en cart_io.c (IWRAM), porque la lectura los usa. */
extern uint8_t  sd_resp[17];
extern uint8_t  sd_high_cap;
void     sdbus_clocks(unsigned per_access);
void     sdbus_speed(int fast);
unsigned sdbus_idle(void);                /* último STATUS; con ST_BUSY si agotó la espera */
void     sdbus_dat_out(unsigned b);
unsigned sdbus_dat_in(void);
int      sd_command(unsigned index, uint32_t arg);
int      sd_wait_ready(void);             /* espera el fin de «ocupado» (DAT0 alto): 0 = lista */
void     sd_stream_mark(uint32_t next);   /* para la escritura: flujo abierto, y su siguiente sector */
uint32_t sd_wstream_next(void);           /* siguiente sector del de escritura, o ~0 si no hay */
void     dma_run(uint32_t regs, const volatile void *src, volatile void *dst, unsigned halfwords, unsigned ctl);

#endif
