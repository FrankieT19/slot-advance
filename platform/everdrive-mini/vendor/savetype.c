/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "savetype.h"
/* ---------- detección del tipo de guardado ----------
 *
 * Toda ROM de GBA lleva una cadena ASCII puesta por el SDK oficial que dice
 * cómo guarda: "EEPROM_V", "SRAM_V", "FLASH_V", "FLASH512_V", "FLASH1M_V".
 * La pone el propio juego, así que es la fuente de verdad — mejor que
 * cualquier base de datos externa, y funciona también con homebrew.
 *
 * Verificado contra las 52 ROM de la tarjeta: la firma coincide con el
 * bram-db.dat de Krikzz en **52 de 52**, cero discrepancias. Desde el
 * 2026-10-07 es la ÚNICA autoridad (Warp Drive no usa nada de Krikzz): se
 * recorre la ROM la primera vez que se lanza y el resultado queda en
 * WARPDRIVE/SISTEMA/TIPOS.BIN (savesd.c).
 */

#define RANK_NONE 0
#define RANK_SRM  1
#define RANK_EEP  2
#define RANK_FL64 3
#define RANK_F128 4

u8 save_rank;          /* el más específico gana */
u8 save_rtc_sig;       /* «SIIRTC_V»: la biblioteca del reloj del SDK */
u8 save_tail[12];           /* cola del trozo anterior: una firma puede
                               * quedar partida entre dos búferes */

/* Las firmas, y dónde lleva cada una su «_V». Todas acaban en «_V» y lo
 * llevan UNA sola vez (la «_F» de SRAM_F_V no va seguida de V): cada firma
 * completa del búfer es exactamente un «_V» con la firma delante. Se buscan
 * los «_V» —de cuatro en cuatro bytes mientras no haya «_»— y sólo ahí se
 * compara. Mismo resultado que mirar las firmas en cada byte (lo comprueba
 * tools/sigtest.c contra esa versión), varias veces más deprisa: desde el
 * 2026-10-07 se recorre la ROM entera la primera vez que se lanza un juego,
 * para saber cómo guarda sin la base de datos de Krikzz. */
static const struct { char s[12]; u8 len, off, rank; } SIGS[] = {
    { "FLASH1M_V",  9, 7, RANK_F128 },
    { "FLASH512_V", 10, 8, RANK_FL64 },
    { "FLASH_V",    7, 5, RANK_FL64 },
    { "EEPROM_V",   8, 6, RANK_EEP },
    { "SRAM_F_V",   8, 6, RANK_SRM },
    { "SRAM_V",     6, 4, RANK_SRM },
    { "SIIRTC_V",   8, 6, 0xFF },          /* el reloj: no es un tipo */
};
#define NSIGS ((int)(sizeof SIGS / sizeof SIGS[0]))

SAVETYPE_IWRAM
static void sig_at(const u8 *p, u32 n, u32 j)
{
    for (int k = 0; k < NSIGS; k++) {
        u32 off = SIGS[k].off;
        if (j < off || j - off + SIGS[k].len > n) continue;
        const u8 *q = p + j - off;
        u32 i = 0;
        while (i < off && q[i] == (u8)SIGS[k].s[i]) i++;
        if (i < off) continue;
        if (SIGS[k].rank == 0xFF) save_rtc_sig = 1;
        else if (SIGS[k].rank > save_rank) save_rank = SIGS[k].rank;
    }
}

SAVETYPE_IWRAM
void scan_save_sig(const u8 *p, u32 n)
{
    /* NO se corta al primer hallazgo: una ROM puede llevar FLASH_V pronto y
     * FLASH1M_V después, y gana la más específica. La verificación 52/52
     * contra la tarjeta se hizo con el barrido completo. */
    u32 i = 0;
    while (i + 1 < n) {
        if (!((unsigned long)(p + i) & 3) && i + 4 <= n) {
            u32 x = *(const u32 *)(const void *)(p + i) ^ 0x5F5F5F5Fu;   /* «_» -> byte 0 */
            if (!((x - 0x01010101u) & ~x & 0x80808080u)) { i += 4; continue; }
        }
        if (p[i] == '_' && p[i + 1] == 'V') sig_at(p, n, i);
        i++;
    }
}

/* Recorrer un fichero por trozos: b[0..SIG_KEEP) guarda la cola del trozo
 * anterior y el nuevo va en b[SIG_KEEP..SIG_KEEP+got). Una firma (10 bytes
 * como mucho) partida entre dos trozos se ve entera. *keep = 0 al empezar. */
void scan_save_chunk(u8 *b, u32 got, u32 *keep)
{
    scan_save_sig(b + SIG_KEEP - *keep, *keep + got);
    for (u32 k = 0; k < SIG_KEEP; k++) b[k] = b[got + k];
    *keep = got + *keep >= SIG_KEEP ? SIG_KEEP : got + *keep;
}

/* EN IWRAM, IGUAL QUE scan_save_sig. No es simetría estética: launch() la
 * llama DESPUÉS de que el juego haya sobrescrito toda la PSRAM. Sin este
 * atributo el binario la deja en 0x080030e0 y esa llamada ejecuta los bytes
 * del juego como si fueran instrucciones del menú. */
SAVETYPE_IWRAM
u8 rank_to_save_type(u8 r)
{
    switch (r) {
    case RANK_F128: return SAV_FLA128;
    case RANK_FL64: return SAV_FLA64;
    case RANK_EEP:  return SAV_EEP;
    case RANK_SRM:  return SAV_SRM;
    default:        return SAV_SRM;   /* sin firma: SRAM es lo más inocuo */
    }
}
