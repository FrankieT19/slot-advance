/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Cambiar entre Warp Drive y el sistema de Krikzz en cualquier orden, sin
 * perder partidas (savesd.c + krikzz_reg.c), en una microSD de mentira.
 *
 * FatFs de verdad sobre un disco en memoria y un cartucho de mentira. El
 * sistema de Krikzz se imita aquí (kz_boot, kz_launch) con lo que hace según
 * el comportamiento del sistema de fábrica 1.16 y 1.17, que es el mismo en las dos:
 *   - al encender: sin registro o con el CRC mal, lo rehace («default-game.gba»,
 *     tipo 0, 0x162 = 0, 0x166 = 1) y no vuelca; con la marca 0x168 a 1 y
 *     tipo 1..4, vuelca el cartucho a la partida de su juego (salvo que esté
 *     todo a 0xFF), sin .bak, y pone la marca a 0;
 *   - al lanzar: el registro dice el juego nuevo, carga su partida en el
 *     cartucho (si no tiene fichero, el cartucho se queda como estaba) y
 *     pone la marca a 1.
 * Los registros son reales (kreg_fixtures.h), con la ruta sintética.
 *
 * Cada caso juega sesiones con contenido distinto y comprueba que cada
 * fichero acaba con la ÚLTIMA sesión de SU juego y nunca con la de otro. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "fatfs/ff.h"
#include "fatfs/diskio.h"

#include "../vendor/savesd.c"
unsigned char savesd_buf[SAVE_BUF_MAX];
#include "../vendor/krikzz_reg.c"
#include "kreg_fixtures.h"

/* ---- disco en memoria ---- */
#define NSEC (64 * 1024 * 2)
static unsigned char disk[NSEC][512];
DSTATUS disk_initialize(BYTE p) { (void)p; return 0; }
DSTATUS disk_status(BYTE p) { (void)p; return 0; }
DRESULT disk_read(BYTE p, BYTE *b, DWORD s, UINT n) { (void)p; if (s + n > NSEC) return RES_PARERR; memcpy(b, disk[s], n * 512); return RES_OK; }
DRESULT disk_write(BYTE p, const BYTE *b, DWORD s, UINT n) { (void)p; if (s + n > NSEC) return RES_PARERR; memcpy(disk[s], b, n * 512); return RES_OK; }
DRESULT disk_ioctl(BYTE p, BYTE c, void *b)
{
    (void)p;
    if (c == GET_SECTOR_COUNT) { *(DWORD *)b = NSEC; return RES_OK; }
    if (c == GET_BLOCK_SIZE) { *(DWORD *)b = 1; return RES_OK; }
    if (c == GET_SECTOR_SIZE) { *(WORD *)b = 512; return RES_OK; }
    return RES_OK;
}
DWORD get_fattime(void) { return ((DWORD)46 << 25) | (10 << 21) | (9 << 16); }
int storage_write_batch(int on) { (void)on; return 0; }

/* ---- cartucho: los bytes de la partida; la EEPROM, en su copia de un bit por byte ---- */
static unsigned char cart[131072];
void savexfer_from_cart(u8 type, u8 *dst, u32 len) { (void)type; memcpy(dst, cart, len); }
void savexfer_eeprom_shadow(u8 *dst, u32 len) { for (u32 i = 0; i < len; i++) dst[i] = (u8)(0xFE | ((cart[i >> 3] >> (7 - (i & 7))) & 1)); }
void savexfer_to_cart(u8 type, u8 *src, u32 len) { (void)type; memcpy(cart, src, len); }

static FATFS fs;
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("  FALLO  "); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define KF "GBASYS/sys/registery.dat"

static void fresh(void)
{
    static unsigned char work[4096];
    memset(disk, 0, sizeof disk);
    f_mount(0, "", 0);
    if (f_mkfs("", &(MKFS_PARM){.fmt=FM_FAT32 | FM_SFD,.au_size=512}, work, sizeof work) != FR_OK) { printf("f_mkfs falló\n"); exit(2); }

    f_mount(&fs,"",1);
    f_mkdir("GBASYS");f_mkdir("GBASYS/save");f_mkdir("GBASYS/emusave");
    f_mkdir("SYSTEM");f_mkdir("SYSTEM/SLOT");f_mkdir("SYSTEM/SLOT/MINI");
    memset(cart, 0xFF, sizeof cart);
}
static long get_file(const char *p, unsigned char *b, long cap)
{
    FIL f; UINT n = 0;
    if (f_open(&f, p, FA_READ) != FR_OK) return -1;
    long sz = (long)f_size(&f);
    if (sz > cap) sz = cap;
    f_read(&f, b, (UINT)sz, &n); f_close(&f);
    return (long)n;
}
static void put_file(const char *p, const unsigned char *b, long n)
{
    FIL f; UINT w;
    f_open(&f, p, FA_WRITE | FA_CREATE_ALWAYS); f_write(&f, b, (UINT)n, &w); f_close(&f);
}
static int exists(const char *p) { return f_stat(p, 0) == FR_OK; }
static u32 crc_of(const unsigned char *b) { return crc32_calc(b, 0x16C); }
static void seal(unsigned char *k) { wr32(k + 0x16C, crc_of(k)); }
static int kvalid(const unsigned char *k) { return rd32(k + 0x16C) == crc_of(k); }
static int kflag(void) { unsigned char k[368]; return get_file(KF, k, 368) == 368 && kvalid(k) ? (k[0x168] | k[0x169] << 8) : -1; }

/* Un registro real, con la marca como se pida. */
static void put_kreg(const unsigned char *fix, int flag)
{
    unsigned char k[368];
    memcpy(k, fix, 368);
    k[0x168] = (unsigned char)flag; k[0x169] = 0;
    seal(k);
    f_mkdir("GBASYS/sys");
    put_file(KF, k, 368);
}

static u32 size_of(u8 db, int eep8k) { return db == DB_EEP ? (eep8k ? 8192u : 512u) : savesd_size_of(db); }

/* Una sesión de juego: el cartucho queda con la partida «g:s». */
static void play(int g, int s, u8 db, int eep8k)
{
    u32 n = size_of(db, eep8k);
    memset(cart, 0xFF, sizeof cart);
    for (u32 i = 0; i < n; i++) cart[i] = (unsigned char)((g * 37 + s * 11 + i * 13) & 0x7F);
}
/* ¿Tiene el fichero exactamente la partida «g:s»? */
static int holds(const char *p, int g, int s, u8 db, int eep8k)
{
    static unsigned char b[131072];
    u32 n = size_of(db, eep8k);
    if (get_file(p, b, sizeof b) != (long)n) return 0;
    for (u32 i = 0; i < n; i++) if (b[i] != (unsigned char)((g * 37 + s * 11 + i * 13) & 0x7F)) return 0;
    return 1;
}

/* ---- el sistema de Krikzz, imitado ---- */
static void kz_save_path(const unsigned char *k, char *out)
{
    const char *ext = k[0x15D] == 1 ? ".eep" : k[0x15D] == 2 ? ".srm" : ".fla";
    const char *base = (const char *)k;
    for (const char *s = (const char *)k; *s; s++) if (*s == '/') base = s + 1;
    const char *dot = 0;
    for (const char *s = base; *s; s++) if (*s == '.') dot = s;
    sprintf(out, "%s%.*s%s", k[0x15F] ? "GBASYS/emusave/" : "GBASYS/save/", (int)(dot - base), base, ext);
}
static int kz_boot(void)                 /* 1 si volcó algo */
{
    unsigned char k[368];
    if (get_file(KF, k, 368) != 368 || !kvalid(k)) {
        memset(k, 0, 368); strcpy((char *)k, "default-game.gba"); k[0x166] = 1;
        seal(k); f_mkdir("GBASYS/sys"); put_file(KF, k, 368);
        return 0;
    }
    if (!(k[0x168] | k[0x169])) return 0;
    int wrote = 0;
    u8 t = k[0x15D];
    if (t >= 1 && t <= 4) {
        u32 n = t == 1 ? 8192 : savesd_size_of(t), blank = 1;
        for (u32 i = 0; i < n; i++) if (cart[i] != 0xFF) blank = 0;
        if (t == 1) { n = 512; for (u32 i = 512; i < 1024; i++) if (cart[i] != 0xFF) n = 8192; }
        if (!blank) { char p[400]; kz_save_path(k, p); put_file(p, cart, n); wrote = 1; }
    }
    k[0x168] = 0; k[0x169] = 0; seal(k); put_file(KF, k, 368);
    return wrote;
}
static void kz_launch(const char *path, u8 type, int emu)
{
    unsigned char k[368];
    get_file(KF, k, 368);
    memset(k, 0, 0x144); strcpy((char *)k, path);
    k[0x15D] = type; k[0x15F] = (unsigned char)emu;
    if (!(k[0x168] | k[0x169]) && type >= 1 && type <= 4) {
        static unsigned char b[131072]; char p[400];
        kz_save_path(k, p);
        long n = get_file(p, b, sizeof b);
        if (n > 0) memcpy(cart, b, (size_t)n);          /* sin fichero: el cartucho, tal cual */
    }
    k[0x168] = 1; k[0x169] = 0; seal(k); put_file(KF, k, 368);
}

/* registery.dat que no se deja reescribir de ninguna manera: sólo lectura, y
 * el .bak es una carpeta con algo dentro (ni se borra ni se renombra encima). */
static void block_k(void)
{
    f_mkdir("GBASYS/sys/registery.bak"); f_mkdir("GBASYS/sys/registery.bak/x");
    f_chmod(KF, AM_RDO, AM_RDO);
}
static void unblock_k(void)
{
    f_chmod(KF, 0, AM_RDO);
    f_unlink("GBASYS/sys/registery.bak/x"); f_unlink("GBASYS/sys/registery.bak");
}

/* ---- Warp Drive: lanzar (restaurar + registrar) y arrancar (volcar) ---- */
static void wd_launch(const char *path, u8 db, int emu)
{
    unsigned char h[0xC0];
    memset(h, 0, sizeof h); memcpy(h + 0xA0, "TEST TITLE  ", 12); memcpy(h + 0xAC, "ATST", 4); h[0xB0] = '0'; h[0xB1] = '1'; h[0xBD] = 0x5A;
    u32 n = savesd_prepare_ex(path, db, emu);
    memset(cart, 0xFF, sizeof cart);
    memcpy(cart, savesd_buf, n);
    savesd_register_ex(path, h, 1u << 22, db, 0, emu);
}
#define wd_boot() savesd_dump_pending()

#define X  "/Juego X.gba"
#define XS "GBASYS/save/Juego X.srm"
#define Y  "/Juego Y.gba"
#define YS "GBASYS/save/Juego Y.srm"
#define Z  "/Juego Z.gba"
#define ZS "GBASYS/save/Juego Z.fla"
#define Q  "/Juego Q.gba"                   /* no guarda: tipo 0 */

__declspec(dllexport) int run_tests(void)
{
    /* 1. Krikzz -> Warp Drive sin encender antes (el paso 0 del LEEME, sin hacer). */
    fresh(); put_kreg(K_SRAM_DONE, 0);
    play(2, 0, DB_SRM, 0); put_file(YS, cart, 32768);
    kz_boot(); kz_launch(Y, 2, 0); play(2, 1, DB_SRM, 0);           /* jugar Y con Krikzz */
    CHECK(wd_boot() == DUMP_OK && holds(YS, 2, 1, DB_SRM, 0), "1: Warp Drive no guardó la última sesión de Krikzz (%d)", savesd_last_dump.result);
    CHECK(kflag() == 0, "1: el registro de Krikzz sigue pendiente");
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    CHECK(wd_boot() == DUMP_OK && holds(XS, 1, 1, DB_SRM, 0) && holds(YS, 2, 1, DB_SRM, 0), "1: después, con Warp Drive");

    /* 2. Warp Drive -> Krikzz sin encender antes, en una tarjeta SIN registro:
     *    Warp Drive lo crea, y Krikzz vuelca X a SU fichero. */
    fresh();
    CHECK(!exists(KF), "2: había registro");
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    {   unsigned char k[368];
        CHECK(get_file(KF, k, 368) == 368 && kvalid(k) && !strcmp((char *)k, X) && k[0x15D] == DB_SRM && k[0x168] == 1 &&
              k[0x160] == 0 && k[0x162] == 0 && k[0x164] == 0 && k[0x166] == 1, "2: registro creado mal"); }
    CHECK(kz_boot() == 1 && holds(XS, 1, 1, DB_SRM, 0), "2: Krikzz no volcó X a su fichero");
    kz_launch(Y, 2, 0); play(2, 1, DB_SRM, 0);
    kz_boot();
    CHECK(holds(YS, 2, 1, DB_SRM, 0) && holds(XS, 1, 1, DB_SRM, 0), "2: con Krikzz después");
    /* y de vuelta a Warp Drive: CARTUCHO.BIN sigue «pendiente X», pero Krikzz
     * arrancó después: no se vuelca el cartucho (que es de Y) encima de X. */
    wd_boot();
    CHECK(holds(XS, 1, 1, DB_SRM, 0) && holds(YS, 2, 1, DB_SRM, 0), "2: de vuelta, X o Y pisados");

    /* 3. Ida y vuelta sin encender nunca en el cambio, y lo pendiente de los dos a la vez. */
    fresh(); put_kreg(K_FLA64_PEND, 0);
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    kz_boot(); kz_launch(Y, 2, 0); play(2, 1, DB_SRM, 0);              /* Krikzz sin encender después */
    CHECK(wd_boot() == DUMP_OK, "3: vuelta a Warp Drive (%d)", savesd_last_dump.result);
    CHECK(holds(XS, 1, 1, DB_SRM, 0) && holds(YS, 2, 1, DB_SRM, 0), "3: X o Y mal tras ida y vuelta");
    wd_launch(Z, DB_FLA64, 0); play(3, 1, DB_FLA64, 0);
    kz_boot();
    CHECK(holds(ZS, 3, 1, DB_FLA64, 0) && holds(XS, 1, 1, DB_SRM, 0) && holds(YS, 2, 1, DB_SRM, 0), "3: tercera vuelta");
    CHECK(wd_boot() != DUMP_OK && holds(ZS, 3, 1, DB_FLA64, 0), "3: Warp Drive volvió a volcar Z");

    /* 4. Krikzz lanza un juego sin partida (tipo 0) después de otro: Warp Drive no vuelca nada. */
    fresh(); put_kreg(K_FLA64_PEND, 0);
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    kz_boot(); kz_launch(Y, 2, 0); play(2, 1, DB_SRM, 0);
    kz_boot(); kz_launch(Q, 0, 0);
    CHECK(wd_boot() == DUMP_NADA, "4: volcó algo (%d)", savesd_last_dump.result);
    CHECK(holds(XS, 1, 1, DB_SRM, 0) && holds(YS, 2, 1, DB_SRM, 0), "4: X o Y pisados");
    CHECK(kflag() == 0, "4: quedó pendiente");

    /* 5. Borran registery.dat a mano y Krikzz lo rehace sin lanzar nada: lo del cartucho es X. */
    fresh(); put_kreg(K_FLA64_PEND, 0);
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    f_unlink(KF);
    kz_boot();
    CHECK(wd_boot() == DUMP_OK && holds(XS, 1, 1, DB_SRM, 0), "5: tras rehacerlo Krikzz, X no se guardó (%d)", savesd_last_dump.result);

    /* 6. Un registro que no es válido (otro CRC, otro tamaño): no se toca nunca. */
    for (int v = 0; v < 2; v++) {
        unsigned char junk[400], back[400];
        fresh();
        for (int i = 0; i < 400; i++) junk[i] = (unsigned char)(i * 7);
        memcpy(junk, "/Otro Juego.gba", 16);
        f_mkdir("GBASYS/sys"); put_file(KF, junk, v ? 400 : 368);
        CHECK(wd_boot() == DUMP_DUDOSO && !savesd_idle(), "6.%d: siguió un registro inválido", v);
        wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
        CHECK(wd_boot() == DUMP_DUDOSO && !savesd_idle() && !exists(XS), "6.%d: Warp Drive dejó de guardar", v);
        savesd_forget_cart(X);
        CHECK(get_file(KF, back, sizeof back) == (v ? 400 : 368) && !memcmp(back, junk, v ? 400 : 368), "6.%d: se tocó", v);
    }

    /* 7. Cada tipo de guardado, con registros reales pendientes (Krikzz -> Warp Drive). */
    struct { const unsigned char *fix; const char *file; int eep8k; } T[] = {
        { K_EEP512_PEND,  "GBASYS/save/Juego B.eep", 0 },          /* EEPROM 512 B */
        { K_EEP8K_DONE,  "GBASYS/save/Juego F.eep", 1 },          /* EEPROM 8 KB */
        { K_SRAM_DONE, "GBASYS/save/Juego E.srm", 0 },   /* SRAM (FRAM) */
        { K_FLA64_PEND,    "GBASYS/save/Juego C.fla", 0 },           /* FLASH 64 */
        { K_FLA128_DONE,  "GBASYS/save/Juego D.fla", 0 },  /* FLASH 128 + reloj */
        { K_EMU_PEND,   "GBASYS/emusave/Juego G.srm", 0 },                       /* emulado */
        { K_EMU_DONE,    "GBASYS/emusave/Juego H.srm", 0 },                            /* emulado */
        { K_SRAM_RTC_PEND,  "GBASYS/save/Juego A.srm", 0 },                              /* escrito por GBAOS 1.16 */
    };
    for (int i = 0; i < (int)(sizeof T / sizeof T[0]); i++) {
        u8 db = T[i].fix[0x15D];
        fresh(); put_kreg(T[i].fix, 1);
        if (T[i].eep8k) { play(9, 0, db, 1); put_file(T[i].file, cart, 8192); }      /* el de 8 KB ya tenía fichero */
        else if (i == 0) { play(9, 0, db, 0); put_file(T[i].file, cart, 512); }
        play(10 + i, 1, db, T[i].eep8k);
        CHECK(wd_boot() == DUMP_OK && holds(T[i].file, 10 + i, 1, db, T[i].eep8k), "7.%d: %s no se volcó bien (%d)", i, T[i].file, savesd_last_dump.result);
        unsigned char k[368], want[368];
        memcpy(want, T[i].fix, 368); want[0x168] = 0; want[0x169] = 0; seal(want);
        CHECK(get_file(KF, k, 368) == 368 && !memcmp(k, want, 368), "7.%d: registro cambiado más allá de la marca", i);
        unsigned char kb[368], prev[368];
        memcpy(prev, T[i].fix, 368); prev[0x168] = 1; prev[0x169] = 0; seal(prev);
        CHECK(get_file("GBASYS/sys/registery.bak", kb, 368) == 368 && !memcmp(kb, prev, 368), "7.%d: sin .bak del registro", i);
        CHECK(!exists("GBASYS/sys/registery.tmp"), "7.%d: quedó el .tmp", i);
        if (i == 0) {
            static unsigned char b[512];
            CHECK(get_file("GBASYS/save/Juego B.eep.bak", b, 512) == 512, "7.0: sin .bak de la partida");
        }
    }

    /* 8. Cartucho en blanco con Krikzz pendiente: no se escribe nada, y no queda pendiente. */
    fresh(); put_kreg(K_FLA64_PEND, 1);
    play(5, 0, DB_FLA64, 0); put_file("GBASYS/save/Juego C.fla", cart, 65536);
    memset(cart, 0xFF, sizeof cart);
    CHECK(wd_boot() == DUMP_VACIO && holds("GBASYS/save/Juego C.fla", 5, 0, DB_FLA64, 0), "8: cartucho en blanco escrito (%d)", savesd_last_dump.result);
    CHECK(kflag() == 0, "8: quedó pendiente");

    /* 9. Los dos pendientes del mismo lanzamiento: se vuelca una vez y quedan los dos a cero. */
    fresh(); put_kreg(K_EEP8K_DONE, 0);
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    CHECK(kflag() == 1, "9: el lanzamiento no dejó pendiente el de Krikzz");
    CHECK(wd_boot() == DUMP_OK && holds(XS, 1, 1, DB_SRM, 0) && kflag() == 0, "9: volcado");
    CHECK(wd_boot() == DUMP_NADA, "9: segundo arranque volcó otra vez");
    CHECK(kz_boot() == 0 && holds(XS, 1, 1, DB_SRM, 0), "9: Krikzz volcó otra vez tras Warp Drive");

    /* 10. Lo que Warp Drive escribe en el registro, contra uno real: mismos campos. */
    {
        fresh(); put_kreg(K_FLA128_DONE, 0);
        unsigned char h[0xC0], k[368];
        memset(h, 0, sizeof h);
        memcpy(h + 0xAC, K_FLA128_DONE + 0x144, 4); h[0xB0] = K_FLA128_DONE[0x14C]; h[0xB1] = K_FLA128_DONE[0x14D];
        memcpy(h + 0xA0, K_FLA128_DONE + 0x14E, 12); h[0xBD] = K_FLA128_DONE[0x15C];
        savesd_register_ex((const char *)K_FLA128_DONE, h, rd32(K_FLA128_DONE + 0x148), K_FLA128_DONE[0x15D], K_FLA128_DONE[0x15E], 0);
        get_file(KF, k, 368);
        int pl = (int)strlen((const char *)K_FLA128_DONE) + 1;
        CHECK(!memcmp(k, K_FLA128_DONE, (size_t)pl) && !memcmp(k + 0x144, K_FLA128_DONE + 0x144, 0x168 - 0x144) &&
              k[0x168] == 1 && !memcmp(k + 0x16A, K_FLA128_DONE + 0x16A, 2) && kvalid(k), "10: no es el formato del real");
    }

    /* 11. Partidas restaura un juego: ni Warp Drive ni Krikzz vuelcan encima. */
    fresh(); put_kreg(K_EEP8K_DONE, 0);
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    CHECK(savesd_forget_cart(X) && kflag() == 0, "11: olvidar no bajó la marca de Krikzz");
    play(1, 1, DB_SRM, 0); put_file(XS, cart, 32768);                     /* lo restaurado */
    play(7, 7, DB_SRM, 0);
    CHECK(wd_boot() == DUMP_NADA && kz_boot() == 0 && holds(XS, 1, 1, DB_SRM, 0), "11: se volcó encima de lo restaurado");

    /* 12. CARTUCHO.BIN de Warp Drive 1.0 (sin el CRC del registro) y Krikzz
     *     pendiente de otro juego: manda el de Warp Drive, como en 1.0. */
    fresh(); put_kreg(K_FLA64_PEND, 1);
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    put_kreg(K_FLA64_PEND, 1);                                   /* como si nunca se hubiera tocado */
    own_read(); reg[6] = 0; wr32(reg + 8, 0); own_flush();     /* el formato de 1.0 */
    CHECK(wd_boot() == DUMP_OK && holds(XS, 1, 1, DB_SRM, 0) && !exists("GBASYS/save/Juego C.fla") && kflag() == 0,
          "12: CARTUCHO.BIN de 1.0 (%d)", savesd_last_dump.result);

    /* 13. Un registro rehecho por Krikzz (1.16 y 1.17 lo rehacen igual) no es un juego. */
    fresh(); f_mkdir("GBASYS/sys"); kz_boot();
    { unsigned char k[368]; get_file(KF, k, 368); CHECK(kvalid(k) && !strcmp((char *)k, "default-game.gba") && k[0x166] == 1, "13: registro rehecho"); }
    play(4, 4, DB_SRM, 0);
    CHECK(wd_boot() == DUMP_SIN_REGISTRO, "13: volcó con un registro rehecho (%d)", savesd_last_dump.result);

    /* 14. Al lanzar no se pudo escribir registery.dat de ninguna manera:
     *     sigue diciendo el juego de antes, que no es lo que hay en el
     *     cartucho. El CRC apuntado en CARTUCHO.BIN lo delata. */
    fresh(); put_kreg(K_FLA64_PEND, 0);
    block_k();
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    CHECK(kflag() == 0, "14: el registro cambió aunque no se podía escribir");
    CHECK(wd_boot() == DUMP_OK && holds(XS, 1, 1, DB_SRM, 0) && !exists("GBASYS/save/Juego C.fla"),
          "14: volcó al juego del registro viejo (%d)", savesd_last_dump.result);
    unblock_k();

    /* 15. registery.dat deja de poder reescribirse (sonda C de la revisión):
     *     varios arranques seguidos sin volcar nunca sobre el juego que no es,
     *     y con aviso. */
    fresh(); f_mkdir("GBASYS/sys");
    play(1, 0, DB_SRM, 0); put_file(XS, cart, 32768);
    play(2, 0, DB_SRM, 0); put_file(YS, cart, 32768);
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    block_k();
    savesd_kreg_warn = 0;
    CHECK(wd_boot() == DUMP_OK && holds(XS, 1, 1, DB_SRM, 0), "15: arranque 1");
    CHECK(savesd_kreg_warn, "15: arranque 1 sin aviso");
    wd_launch(Y, DB_SRM, 0); play(2, 1, DB_SRM, 0);
    CHECK(savesd_kreg_warn, "15: lanzar sin aviso");
    CHECK(wd_boot() == DUMP_OK && holds(YS, 2, 1, DB_SRM, 0), "15: arranque 2 (%d)", savesd_last_dump.result);
    for (int b = 3; b <= 5; b++) {
        int d = wd_boot();
        CHECK(d != DUMP_OK && holds(XS, 1, 1, DB_SRM, 0) && holds(YS, 2, 1, DB_SRM, 0),
              "15: arranque %d volcó sobre el juego que no es (%d)", b, d);
    }
    unblock_k();
    CHECK(wd_boot() != DUMP_OK && kflag() == 0 && holds(XS, 1, 1, DB_SRM, 0), "15: al poder escribir, no baja la marca vieja");
    CHECK(kz_boot() == 0 && holds(XS, 1, 1, DB_SRM, 0), "15: Krikzz siguió el registro viejo");

    /* Mini: if the verified temporary registry cannot be written, keep
       the previous record intact and block launch rather than truncating it. */
    fresh();put_kreg(K_FLA64_PEND,1);play(5,5,DB_FLA64,0);
    f_mkdir("GBASYS/sys/registery.tmp");f_mkdir("GBASYS/sys/registery.tmp/x");
    wd_boot();CHECK(kflag()==1 && !savesd_idle(),"16: failed commit must remain pending");
    {unsigned char h[192]={0};CHECK(!savesd_register(X,h,1<<22,DB_SRM,0),"16: launch cannot bypass failed registry write");}
    CHECK(!savesd_idle(),"16: unresolved registry must block switching games");

    /* 17. Y si no se puede de ninguna manera: aviso al arrancar y al lanzar. */
    fresh(); put_kreg(K_FLA64_PEND, 1);
    play(5, 5, DB_FLA64, 0);
    block_k(); savesd_kreg_warn = 0;
    CHECK(wd_boot() == DUMP_OK && holds("GBASYS/save/Juego C.fla", 5, 5, DB_FLA64, 0) && savesd_kreg_warn, "17: sin aviso al arrancar");
    savesd_kreg_warn = 0;
    wd_launch(X, DB_SRM, 0);
    CHECK(savesd_kreg_warn, "17: sin aviso al lanzar");
    unblock_k();

    /* 18. Al lanzar no se pudo escribir y Krikzz lanza luego un juego sin
     *     partida (sonda B): lo del cartucho sigue siendo X y se vuelca. */
    fresh(); put_kreg(K_FLA64_PEND, 0);
    play(1, 0, DB_SRM, 0); put_file(XS, cart, 32768);
    block_k();
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    unblock_k();
    kz_boot(); kz_launch(Q, 0, 0);
    CHECK(wd_boot() == DUMP_OK && holds(XS, 1, 1, DB_SRM, 0), "18: no se volcó X (%d)", savesd_last_dump.result);

    /* 19. Registro de otro formato; Krikzz lo rehace y lanza un juego sin
     *     partida (sonda B2): igual. */
    fresh(); f_mkdir("GBASYS/sys"); { unsigned char j[400]; memset(j, 0x5A, sizeof j); put_file(KF, j, sizeof j); }
    play(1, 0, DB_SRM, 0); put_file(XS, cart, 32768);
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    kz_boot(); kz_launch(Q, 0, 0);
    CHECK(wd_boot() == DUMP_OK && holds(XS, 1, 1, DB_SRM, 0), "19: no se volcó X (%d)", savesd_last_dump.result);

    /* 20. Se fue la luz entre los dos renombrados: falta registery.dat y queda
     *     el .tmp verificado. Se adopta. */
    fresh(); put_kreg(K_FLA64_PEND, 0);
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    {   unsigned char k[368];
        get_file(KF, k, 368); f_unlink(KF); put_file("GBASYS/sys/registery.tmp", k, 368); }
    f_unlink("SYSTEM/SLOT/MINI/CARTUCHO.BIN");
    CHECK(wd_boot() == DUMP_OK && holds(XS, 1, 1, DB_SRM, 0) && kflag() == 0 && !exists("GBASYS/sys/registery.tmp"), "20: no se adoptó el .tmp");

    /* 21. Borran registery.dat a mano y queda un .bak pendiente: no se
     *     resucita (parecería nuevo y volcaría sobre su juego). */
    fresh(); put_kreg(K_FLA64_PEND, 0);
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0);
    CHECK(wd_boot() == DUMP_OK, "21: volcado");
    put_kreg(K_FLA64_PEND, 1); f_unlink("GBASYS/sys/registery.bak"); f_rename(KF, "GBASYS/sys/registery.bak");
    play(9, 9, DB_SRM, 0);
    CHECK(wd_boot() != DUMP_OK && !exists("GBASYS/save/Juego C.fla") && !exists(KF), "21: resucitó el .bak");

    /* 22. Subida desde 1.0 (sonda E): CARTUCHO.BIN de 1.0, nada pendiente, y un
     *     registery.dat pendiente de otro juego. No se sabe de quién es el
     *     cartucho: no se copia, se baja su marca y se avisa una vez. */
    fresh();
    play(3, 3, DB_SRM, 0); put_file("GBASYS/save/Juego A.srm", cart, 32768);
    play(1, 0, DB_SRM, 0); put_file(XS, cart, 32768);
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0); wd_boot();
    put_kreg(K_SRAM_RTC_PEND, 1);
    own_read(); reg[4] = 0; reg[6] = 0; wr32(reg + 8, 0); own_flush();      /* el formato de 1.0 */
    savesd_kreg_warn = 0;
    CHECK(wd_boot() == DUMP_AMBIGUO && holds("GBASYS/save/Juego A.srm", 3, 3, DB_SRM, 0) && (savesd_kreg_warn & KWARN_AMBIGUO) &&
          !strcmp(savesd_last_dump.name, "Juego A.gba"), "22: subida desde 1.0 (%d)", savesd_last_dump.result);
    CHECK(kflag() == 0 && kz_boot() == 0 && holds("GBASYS/save/Juego A.srm", 3, 3, DB_SRM, 0), "22: Krikzz volcó después");
    savesd_kreg_warn = 0;
    CHECK(wd_boot() == DUMP_NADA && !savesd_kreg_warn, "22: avisó dos veces");

    /* 23. Lanzamiento que vuelve con error tras registrarse (el cargador
     *     llama a savesd_launch_failed, que acaba en savesd_forget_cart): el
     *     cartucho sigue con lo de antes y ningún registro dice ese juego. */
    fresh(); f_mkdir("GBASYS/sys");
    play(1, 0, DB_SRM, 0); put_file(XS, cart, 32768); play(2, 0, DB_SRM, 0); put_file(YS, cart, 32768);
    wd_launch(X, DB_SRM, 0); play(1, 1, DB_SRM, 0); wd_boot();
    {   unsigned char h[0xC0]; memset(h, 0, sizeof h);
        savesd_prepare_ex(Y, DB_SRM, 0); savesd_register_ex(Y, h, 1u << 22, DB_SRM, 0, 0); }
    CHECK(kflag() == 1, "23: el lanzamiento no registró");
    CHECK(savesd_forget_cart(Y) && kflag() == 0, "23: deshacer");
    CHECK(wd_boot() != DUMP_OK && holds(YS, 2, 0, DB_SRM, 0), "23: Warp Drive volcó X sobre Y");
    CHECK(kz_boot() == 0 && holds(YS, 2, 0, DB_SRM, 0), "23: Krikzz volcó X sobre Y");

    printf("%s: Warp Drive <-> sistema de Krikzz sin perder partidas, %d comprobaciones (los dos sentidos, ida y vuelta, cada tipo con registros reales, registro inválido intacto, .bak y .tmp)\n",
           fails ? "FALLO" : "OK", checks);
    return fails ? 1 : 0;
}
