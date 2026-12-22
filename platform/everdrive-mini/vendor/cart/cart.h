/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Capa propia del EverDrive GBA Mini (Warp Drive, 2026-10-06).
 *
 * Escrita a partir de docs/HARDWARE-EVERDRIVE.md (hechos del hardware:
 * registros, bits, órdenes y tiempos) y de la especificación SD simplificada.
 *
 *   cart_io.c  — en IWRAM: configuración, chips de guardado, copia a la PSRAM
 *                y lectura de la SD. Es lo que usa la fase 2 del cargador
 *                mientras sobrescribe la PSRAM, así que no puede vivir en ella.
 *   cart_sd.c  — en ROM: arrancar la SD y escribir en ella (sólo en el menú).
 *
 * Toda espera lleva tope: un cartucho que no responde da error, no cuelga. */
#ifndef CART_H
#define CART_H
#include <stdint.h>

/* Tipos cortos como macros, como los daba la capa anterior: buena parte del
 * firmware los toma de aquí (y otros con typedef antes de incluirnos). */
#ifndef u8
#define u8  unsigned char
#endif
#ifndef u16
#define u16 unsigned short
#endif
#ifndef u32
#define u32 unsigned int
#endif

/* Chip de guardado que emula el cartucho (bits 4-6 de CONFIG). */
enum {
    CART_SAVE_NONE     = 0x00,
    CART_SAVE_EEPROM   = 0x10,
    CART_SAVE_SRAM     = 0x20,
    CART_SAVE_FLASH64  = 0x40,
    CART_SAVE_FLASH128 = 0x50,
};

/* Bits de dirección de la EEPROM: 6 para la de 512 B, 14 para la de 8 KB. */
enum { CART_EEP_512 = 6, CART_EEP_8K = 14 };

/* Errores de la SD (0 = bien). */
enum { SD_OK = 0, SD_E_INIT, SD_E_CMD, SD_E_CRC, SD_E_TIMEOUT, SD_E_READ, SD_E_WRITE, SD_E_STOP };

/* ---- cartucho (cart_io.c, IWRAM) ---- */
int  cart_begin(void);                          /* desbloquear y configuración del menú */
void cart_set_save(unsigned kind);              /* CART_SAVE_* */
void cart_set_rtc(int on);                      /* puertos del reloj */
void cart_set_big_rom(int over_16mb);           /* mapeo para ROM de más de 16 MB */
void cart_set_rom_bank(int high);               /* 1: los 16 MB altos de la PSRAM, en 0x08000000 */
void cart_seal(void);                           /* antes de lanzar: sin registros ni escritura en PSRAM */
void cart_copy_to_rom(const void *src, void *dst, uint32_t bytes);   /* sólo 16 bits, DMA3 */

void cart_sram_read(void *dst, uint32_t off, uint32_t len);
void cart_sram_write(const void *src, uint32_t off, uint32_t len);
void cart_flash_bank(unsigned bank);
int  cart_flash_erase(void);                    /* 0 = borrado confirmado */
void cart_flash_write(const void *src, uint32_t off, uint32_t len);
void cart_eeprom_bits(unsigned bits);           /* CART_EEP_* */
void cart_eeprom_window(uint32_t addr);         /* 0: la de siempre (EEP_WINDOW) */
void cart_eeprom_read(void *dst, uint32_t off, uint32_t len);       /* en bloques de 8 B */
int  cart_eeprom_write(const void *src, uint32_t off, uint32_t len); /* bloques que no confirmaron */

/* ---- microSD ---- */
int  sd_init(void);                             /* cart_sd.c */
int  sd_write(uint32_t sector, const void *src, unsigned count);     /* cart_sd.c */
int  sd_read(uint32_t sector, void *dst, unsigned count);            /* cart_io.c */
int  sd_stop(void);                             /* cierra el flujo abierto, si lo hay */
void sd_write_batch(int on);                    /* cart_sd.c: escrituras seguidas en un solo CMD25 */

/* Con el menú en marcha (cart_sd.c, en ROM: la fase 2 del cargador no los usa).
 * Una tarjeta que tarda o que rechaza un bloque deja de responder hasta que se
 * reinicia; antes, el arranque perdía con eso todas las escrituras que venían
 * detrás (Pokémon Esmeralda, 2026-10-09). sd_write ya reintenta por sí sola. */
int  sd_recover(void);                          /* esperar a que acabe de grabar y reiniciarla */
int  sd_read_safe(uint32_t sector, void *dst, unsigned count);   /* sd_read, y si falla, recuperar y repetir */
int  sd_stop_safe(void);                        /* sd_stop, y si falla, recuperar */
extern unsigned sd_retries, sd_reinits;         /* para el registro del arranque */
extern uint32_t sd_busy_max;                    /* la grabación más larga, en tics de sd_ticks */

#endif
