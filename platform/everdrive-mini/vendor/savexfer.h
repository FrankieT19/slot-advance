/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Transporte de partidas entre la SD y la memoria del cartucho.
 *
 * POR QUÉ ES UN MÓDULO Y NO DOS TROZOS SUELTOS
 * El ciclo tiene dos mitades —escribir al cartucho al lanzar, leerlo al
 * arrancar el menú— y vivían en ficheros distintos, cada una con su propia
 * idea de cómo hablarle al chip. Se desincronizaron dos veces:
 *
 *   1. Una usaba el acceso de SRAM para los tres tipos. Eso sólo vale para
 *      SRAM: un FLASH no se programa por memoria y un EEPROM ni siquiera
 *      está ahí.
 *   2. Una fijaba el tipo de guardado antes de tocar el chip y la otra no. El
 *      tipo no es un dato nuestro: es qué chip emula el FPGA. Sin fijarlo, la
 *      ventana de guardado no corresponde a nada y se lee vacío SIEMPRE.
 *
 * Las dos mitades viven aquí, juntas, para que no puedan volver a divergir. Y
 * se pueden probar en el anfitrión con un cartucho simulado: ver
 * tools/savexfertest.c.
 */
#ifndef SAVEXFER_H
#define SAVEXFER_H

#ifndef u8
#define u8  unsigned char
#endif
#ifndef u32
#define u32 unsigned int
#endif

/* En IWRAM: savexfer_to_cart() la llama launch(), que corre con la PSRAM ya
 * ocupada por el juego. En el anfitrión, sin atributo. */
#ifdef SAVEXFER_HOST
#define SAVEXFER_IWRAM
#else
#define SAVEXFER_IWRAM __attribute__((section(".iwram"), long_call, noinline))
#endif

/* SD -> cartucho. Deja el cartucho configurado con `type`. */
SAVEXFER_IWRAM void savexfer_to_cart(u8 type, u8 *src, u32 len);

/* Cartucho -> RAM. Deja el cartucho configurado con `type`. */
void savexfer_from_cart(u8 type, u8 *dst, u32 len);

/* La copia de la EEPROM emulada que guarda la SRAM del cartucho, en crudo:
 * `len` bytes (hasta 64 KB) desde el 0 de la ventana de SRAM. Deja el
 * cartucho sin tipo. Ver savesd.c, eep_dump(). */
void savexfer_eeprom_shadow(u8 *dst, u32 len);

#endif
