/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Cálculos de calendario comunes a los dos relojes. */
#include "rtc.h"

int rtc_days_in(int year, int month)
{
    static const unsigned char d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month == 2 && (year % 4) == 0) return 29;   /* 2000-2099: basta con %4 */
    return (month >= 1 && month <= 12) ? d[month - 1] : 31;
}

/* Día de la semana (Sakamoto), 0 = domingo. */
int rtc_weekday(int year, int month, int day)
{
    static const unsigned char t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    int y = 2000 + year;
    if (month < 3) y -= 1;
    return (y + y / 4 - y / 100 + y / 400 + t[month - 1] + day) % 7;
}
