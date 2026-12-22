/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Reloj del cartucho (RTC S-3511, el de Pokémon Rubí/Zafiro/Esmeralda).
 *   consola: rtc_ed.c, por los puertos GPIO de 0x080000C4 (protocolo de
 *            pokeemerald, siirtc.c). Esos puertos caen en 0xC4-0xC9 de NUESTRA
 *            cabecera, la zona que crt0.s deja libre precisamente por esto.
 *   emulador del Mac: rtc_rom.c, una hora fija que se puede «ajustar».
 * Valores en binario (no BCD). Año: 0-99 = 2000-2099. */
#ifndef RTC_H
#define RTC_H

typedef struct {
    unsigned char year, month, day, wday, hour, min, sec;
} rtc_t;

int  rtc_read(rtc_t *t);          /* 1 si hay reloj y la lectura es válida */
int  rtc_write(const rtc_t *t);   /* 1 si se escribió */
int  rtc_weekday(int year, int month, int day);   /* 0 = domingo */
int  rtc_days_in(int year, int month);

#endif
