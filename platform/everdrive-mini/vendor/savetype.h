/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Detección del tipo de guardado a partir de la firma de la ROM.
 * Sin dependencias del EverDrive: se verifica en el anfitrión contra ROM reales. */
#ifndef SAVETYPE_H
#define SAVETYPE_H

/* u8 y u32 se declaran con #define y #ifndef, no con typedef: así esta
 * cabecera convive con cualquier otra que ya los defina como macro (un
 * typedef expandiría a `typedef unsigned char unsigned char;`). */
#ifndef u8
#define u8  unsigned char
#endif
#ifndef u32
#define u32 unsigned int
#endif

/* Los bits de tipo de guardado de CONFIG (docs/HARDWARE-EVERDRIVE.md §1),
 * sin dependencias, para poder probar esto en el anfitrión. */
#define SAV_EEP     16
#define SAV_SRM     32
#define SAV_FLA64   64
#define SAV_FLA128  80

#define RANK_NONE 0
#define RANK_SRM  1
#define RANK_EEP  2
#define RANK_FL64 3
#define RANK_F128 4

#ifdef SAVETYPE_HOST
#define SAVETYPE_IWRAM
#else
#define SAVETYPE_IWRAM __attribute__((section(".iwram"), long_call, noinline))
#endif

extern u8 save_rank;
extern u8 save_rtc_sig;     /* la ROM lleva la biblioteca del reloj (SIIRTC_V) */
extern u8 save_tail[12];

void scan_save_sig(const u8 *p, u32 n);
#define SIG_KEEP 12u
void scan_save_chunk(u8 *b, u32 got, u32 *keep);   /* ver savetype.c */
u8   rank_to_save_type(u8 rank);

#endif
