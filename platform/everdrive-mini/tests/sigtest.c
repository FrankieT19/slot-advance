/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* La búsqueda rápida de firmas (savetype.c) contra la de antes, byte a byte.
 *
 * scan_save_sig busca los «_V» de cuatro en cuatro bytes y sólo ahí compara;
 * la versión de antes miraba las firmas en cada byte. Tienen que dar SIEMPRE
 * lo mismo (tipo más específico y reloj): aquí se comparan en búferes al azar
 * con firmas plantadas en cualquier posición y alineación, partidas en el
 * borde, repetidas, a medias («FLASH1M_» sin V, «_V» sin firma) y en los
 * extremos del búfer. Sin ROMs: eso lo hace savetypetest con la microSD. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "savetype.h"

static int match_at(const u8 *p, u32 left, const char *pat)
{
    u32 i = 0;
    while (pat[i]) { if (i >= left || p[i] != (u8)pat[i]) return 0; i++; }
    return 1;
}

static void ref_scan(const u8 *p, u32 n, u8 *rank, u8 *rtc)
{
    for (u32 i = 0; i < n; i++) {
        u32 left = n - i;
        u8 r = RANK_NONE;
        if      (match_at(p + i, left, "FLASH1M_V"))  r = RANK_F128;
        else if (match_at(p + i, left, "FLASH512_V")) r = RANK_FL64;
        else if (match_at(p + i, left, "FLASH_V"))    r = RANK_FL64;
        else if (match_at(p + i, left, "EEPROM_V"))   r = RANK_EEP;
        else if (match_at(p + i, left, "SRAM_F_V"))   r = RANK_SRM;
        else if (match_at(p + i, left, "SRAM_V"))     r = RANK_SRM;
        if (match_at(p + i, left, "SIIRTC_V")) *rtc = 1;
        if (r > *rank) *rank = r;
    }
}

static const char *PL[] = { "FLASH1M_V", "FLASH512_V", "FLASH_V", "EEPROM_V", "SRAM_F_V", "SRAM_V",
                            "SIIRTC_V", "FLASH1M_", "_V", "__V", "SRAM_F", "EEPROM_", "FLASH", "_VV" };

__declspec(dllexport) int run_tests(void)
{
    static u8 mem[8192 + 8];
    unsigned seed = 12345, cases = 0, bad = 0, found = 0;
    for (int t = 0; t < 200000; t++) {
        seed = seed * 1103515245u + 12345u;
        u32 off = (seed >> 8) & 3, n = 1 + ((seed >> 12) % 600);
        u8 *p = mem + off;
        for (u32 i = 0; i < n; i++) {
            seed = seed * 1103515245u + 12345u;
            u32 r = (seed >> 16) & 15;
            p[i] = r < 2 ? '_' : r < 3 ? 'V' : (u8)(seed >> 24);
        }
        int k = (seed >> 4) % 4;
        while (k--) {
            seed = seed * 1103515245u + 12345u;
            const char *s = PL[(seed >> 8) % (sizeof PL / sizeof PL[0])];
            u32 L = (u32)strlen(s);
            if (L > n) continue;
            u32 at = (seed >> 16) % (n - L + 1);
            if (((seed >> 3) & 7) == 0) at = n - L;           /* pegada al final */
            if (((seed >> 3) & 7) == 1) at = 0;               /* al principio */
            memcpy(p + at, s, L);
        }
        u8 rr = 0, rt = 0;
        ref_scan(p, n, &rr, &rt);
        save_rank = 0; save_rtc_sig = 0;
        scan_save_sig(p, n);
        cases++;
        if (rr || rt) found++;
        if (save_rank != rr || save_rtc_sig != rt) {
            if (bad++ < 5) printf("  FALLO  caso %d (n=%u, desfase %u): rápida %u/%u, antes %u/%u\n",
                                  t, n, off, save_rank, save_rtc_sig, rr, rt);
        }
    }
    /* Por trozos, como la primera lectura de una ROM (loader.c, prescan): el
     * mismo resultado que de una vez, con firmas partidas en los bordes. */
    static u8 chunkbuf[SIG_KEEP + 64];
    for (int t = 0; t < 50000; t++) {
        seed = seed * 1103515245u + 12345u;
        u32 n = 1 + ((seed >> 8) % 400), ch = 1 + ((seed >> 20) % 64);
        u8 *p = mem;
        for (u32 i = 0; i < n; i++) { seed = seed * 1103515245u + 12345u; p[i] = (seed >> 16) & 1 ? '_' : (u8)(seed >> 24); }
        for (int k = 0; k < 3; k++) {
            seed = seed * 1103515245u + 12345u;
            const char *s = PL[(seed >> 8) % 7];
            u32 L = (u32)strlen(s);
            if (L <= n) memcpy(p + (seed >> 16) % (n - L + 1), s, L);
        }
        u8 rr = 0, rt = 0;
        ref_scan(p, n, &rr, &rt);
        save_rank = 0; save_rtc_sig = 0;
        u32 keep = 0;
        for (u32 d = 0; d < n; ) {
            u32 got = n - d < ch ? n - d : ch;
            memcpy(chunkbuf + SIG_KEEP, p + d, got);
            scan_save_chunk(chunkbuf, got, &keep);
            d += got;
        }
        cases++;
        if (save_rank != rr || save_rtc_sig != rt) {
            if (bad++ < 5) printf("  FALLO  por trozos de %u, caso %d: %u/%u, de una vez %u/%u\n", ch, t, save_rank, save_rtc_sig, rr, rt);
        }
    }
    printf("%s: búsqueda rápida de firmas igual a la de antes en %u búferes (%u con firma), también por trozos\n",
           bad ? "FALLO" : "OK", cases, found);
    return bad ? 1 : 0;
}
