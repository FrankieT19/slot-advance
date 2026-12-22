/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* GBASYS/sys/registery.dat, el registro del sistema de Krikzz, leído y escrito
 * como DATO (2026-10-09): ni código ni binarios suyos. Sirve para que cambiar entre Warp Drive y ese sistema, en cualquier
 * orden, no pierda partidas.
 *
 * Formato (el del sistema de fábrica, versiones 1.16 y 1.17, idéntico en las dos):
 *
 *   0x000  ruta absoluta de la ROM, terminada en cero     (0x144 bytes)
 *   0x144  código de juego (cabecera 0xAC, 4)   0x148  tamaño de la ROM (u32)
 *   0x14C  fabricante (0xB0, 2)                 0x14E  título (0xA0, 12)
 *   0x15C  complemento (0xBD)   0x15D  tipo de guardado (1 EEPROM, 2 SRAM,
 *          3 FLASH 64, 4 FLASH 128; 0 = no guarda)   0x15E reloj   0x15F emulado
 *   0x160  ajustes de su menú (u16 x4: se conservan tal cual)
 *   0x168  u16 PENDIENTE: lo pone a 1 al lanzar un juego; al encender, si
 *          está a 1, vuelca el cartucho a la partida de ese juego y lo pone a 0
 *   0x16C  CRC32 de los 0x16C bytes anteriores
 *
 * Si falta o el CRC no cuadra, su sistema lo rehace («default-game.gba», tipo
 * 0, ajustes 0x162 = 0 y 0x166 = 1) y no vuelca nada. */
#ifndef KRIKZZ_REG_H
#define KRIKZZ_REG_H

#ifndef u8
#define u8  unsigned char
#endif
#ifndef u32
#define u32 unsigned int
#endif

#define KREG_SIZE 0x170

/* Lo lee a su búfer. 1 válido; 0 no existe; -1 existe y no es válido (otro
 * tamaño u otro CRC: no se toca nunca). Si falta pero queda un .tmp válido
 * (se fue la luz a mitad de escribirlo), se adopta. */
int       kreg_load(void);
u32       kreg_crc(void);              /* CRC del cargado */
int       kreg_pending(void);          /* marca de pendiente a 1 */
u8        kreg_type(void);             /* 0x15D */
u8        kreg_emu(void);              /* 0x15F */
const u8 *kreg_path(void);             /* 0x000, terminada en cero */
int       kreg_is_reset(void);         /* «default-game.gba»: lo rehízo y no lanzó nada */

/* Al lanzar un juego con Warp Drive: el registro dice ese juego, pendiente,
 * como lo dejaría su sistema. Si no existe se crea (con los ajustes que él
 * pondría); si existe y no es válido, no se toca. *crc = el CRC del registro
 * que queda en la tarjeta (0 si no hay ninguno válido). */
#define KREG_NAMED    1     /* el registro dice este juego */
#define KREG_SKIPPED  0     /* registro de otro formato: no se tocó (su sistema lo rehará sin volcar) */
#define KREG_FAILED  -1     /* no se pudo escribir: sigue diciendo lo de antes */
int       kreg_launch(const char *rompath, const u8 *hdr, u32 rom_bytes, u8 db, u8 rtc, int emu, u32 *crc);

/* Marca de pendiente a 0 en el registro cargado, y a la tarjeta. 1 si quedó;
 * si no, el búfer vuelve a ser lo que hay en la tarjeta. */
int       kreg_clear(void);

#endif
