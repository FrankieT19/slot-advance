/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Partidas con el registro propio (savesd.c), en una microSD de mentira.
 *
 * FatFs de verdad sobre un disco en memoria (formateado con su f_mkfs) y un
 * cartucho de mentira (savexfer_from_cart lee de cart[]). Se juegan los
 * casos que pueden perder una partida:
 *   - lanzar, apagar y volcar con el registro propio (CARTUCHO.BIN);
 *   - un registery.dat de Krikzz que no es válido: no se sigue ni se toca
 *     (los válidos, en kregtest.c);
 *   - Partidas restaura o borra (savesd_forget_cart): no se vuelca encima;
 *   - emulados, y una tarjeta recién copiada sin carpetas;
 *   - TIPOS.BIN y los ajustes por juego de SYSTEM/SLOT/MINI/ROMCFG/. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "fatfs/ff.h"
#include "fatfs/diskio.h"

#include "../vendor/savesd.c"
unsigned char savesd_buf[SAVE_BUF_MAX];
#include "../vendor/krikzz_reg.c"

/* ---- disco en memoria ---- */
#define NSEC (64 * 1024 * 2)            /* 64 MB */
static unsigned char disk[NSEC][512];
DSTATUS disk_initialize(BYTE p) { (void)p; return 0; }
DSTATUS disk_status(BYTE p) { (void)p; return 0; }
DRESULT disk_read(BYTE p, BYTE *b, DWORD s, UINT n) { (void)p; if (s + n > NSEC) return RES_PARERR; memcpy(b, disk[s], n * 512); return RES_OK; }
static int fail_writes;                          /* 8: la SD no deja escribir */
DRESULT disk_write(BYTE p, const BYTE *b, DWORD s, UINT n) { (void)p; if (fail_writes) return RES_ERROR; if (s + n > NSEC) return RES_PARERR; memcpy(disk[s], b, n * 512); return RES_OK; }
DRESULT disk_ioctl(BYTE p, BYTE c, void *b)
{
    (void)p;
    if (c == GET_SECTOR_COUNT) { *(DWORD *)b = NSEC; return RES_OK; }
    if (c == GET_BLOCK_SIZE) { *(DWORD *)b = 1; return RES_OK; }
    if (c == GET_SECTOR_SIZE) { *(WORD *)b = 512; return RES_OK; }
    return RES_OK;
}
DWORD get_fattime(void) { return ((DWORD)46 << 25) | (10 << 21) | (7 << 16); }

/* La tanda de escritura (storage_ed.c): aquí se cuenta que se abre y se cierra. */
static int batch_on, batch_opens;
int storage_write_batch(int on) { if (on) batch_opens++; batch_on = on; return 0; }

/* ---- cartucho de mentira ---- */
static unsigned char cart[131072];
void savexfer_from_cart(u8 type, u8 *dst, u32 len) { (void)type; memcpy(dst, cart, len); }
void savexfer_eeprom_shadow(u8 *dst, u32 len) { for (u32 i = 0; i < len; i++) dst[i] = (u8)(0xFE | ((cart[i >> 3] >> (7 - (i & 7))) & 1)); }
void savexfer_to_cart(u8 type, u8 *src, u32 len) { (void)type; memcpy(cart, src, len); }

static FATFS fs;
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("  FALLO  "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void fresh(void)
{
    static unsigned char work[4096];
    memset(disk, 0, sizeof disk);
    f_mount(0, "", 0);
    if (f_mkfs("", &(MKFS_PARM){.fmt=FM_FAT32 | FM_SFD,.au_size=512}, work, sizeof work) != FR_OK) { printf("f_mkfs falló\n"); exit(2); }
    f_mount(&fs, "", 1);
    f_mkdir("GBASYS"); f_mkdir("GBASYS/save"); f_mkdir("SYSTEM"); f_mkdir("SYSTEM/SLOT"); f_mkdir("SYSTEM/SLOT/MINI");
}
static int exists(const char *p) { FILINFO fi; return f_stat(p, &fi) == FR_OK; }
static long fsize(const char *p) { FILINFO fi; return f_stat(p, &fi) == FR_OK ? (long)fi.fsize : -1; }
static int first_byte(const char *p)
{
    FIL f; UINT n; unsigned char b;
    if (f_open(&f, p, FA_READ) != FR_OK) return -1;
    f_read(&f, &b, 1, &n); f_close(&f);
    return n ? b : -1;
}
static void hdr_of(unsigned char *h, const char *code, const char *title)
{
    memset(h, 0, 0xC0);
    memcpy(h + 0xA0, title, strlen(title)); memcpy(h + 0xAC, code, 4); h[0xBD] = 0x42;
}
static void cart_fill(unsigned char v) { for (int i = 0; i < (int)sizeof cart; i++) cart[i] = (unsigned char)(v + (i & 7)); }

/* Un registery.dat de Krikzz que no es válido (su CRC no cuadra): Warp Drive
 * no lo sigue ni lo toca. */
static void put_stray_registry(void)
{
    FIL f; UINT n;
    unsigned char junk[368];
    for (int i = 0; i < 368; i++) junk[i] = (unsigned char)(i * 7);
    memcpy(junk, "/Otro Juego.gba", 16);
    f_mkdir("GBASYS/sys");
    f_open(&f, "GBASYS/sys/registery.dat", FA_WRITE | FA_CREATE_ALWAYS);
    f_write(&f, junk, sizeof junk, &n); f_close(&f);
}
static int stray_intact(void)
{
    FIL f; UINT n = 0;
    unsigned char b[368];
    if (f_open(&f, "GBASYS/sys/registery.dat", FA_READ) != FR_OK) return 0;
    f_read(&f, b, sizeof b, &n); f_close(&f);
    if (n != 368 || memcmp(b, "/Otro Juego.gba", 16)) return 0;
    for (int i = 16; i < 368; i++) if (b[i] != (unsigned char)(i * 7)) return 0;
    return 1;
}

__declspec(dllexport) int run_tests(void)
{
    unsigned char h[0xC0];

    /* 1. Lanzar, apagar, volcar. Nada en GBASYS/sys. */
    fresh();
    hdr_of(h, "AGSE", "GOLDEN SUN");
    CHECK(savesd_register("/Golden Sun.gba", h, 8 << 20, DB_FLA64, 0), "1: registrar");
    CHECK(exists("GBASYS/sys/registery.dat"), "1: no se creó el registro de Krikzz (kregtest.c)");
    CHECK(exists("SYSTEM/SLOT/MINI/CARTUCHO.BIN"), "1: no está el registro propio");
    cart_fill(0x30);
    CHECK(savesd_dump_pending() == DUMP_OK, "1: volcado %d", savesd_last_dump.result);
    CHECK(fsize("GBASYS/save/Golden Sun.fla") == 65536 && first_byte("GBASYS/save/Golden Sun.fla") == 0x30, "1: partida volcada");
    CHECK(batch_opens == 1 && !batch_on, "1: la copia no fue en una tanda cerrada (%d, %d)", batch_opens, batch_on);
    CHECK(savesd_dump_pending() == DUMP_NADA, "1: segundo arranque: ya no hay nada pendiente (%d)", savesd_last_dump.result);
    /* Otra tarjeta jugó otra cosa: el cartucho tiene la partida de otro juego.
     * Al encender con ésta, no se vuelca encima de Golden Sun. */
    cart_fill(0x99);
    CHECK(savesd_dump_pending() == DUMP_NADA && first_byte("GBASYS/save/Golden Sun.fla") == 0x30, "1: con la partida de otra tarjeta en el cartucho, se volcó encima");
    /* Y si se vuelve a lanzar y la partida no cambió: igual, sin reescribir. */
    savesd_register("/Golden Sun.gba", h, 8 << 20, DB_FLA64, 0);
    cart_fill(0x30);
    CHECK(savesd_dump_pending() == DUMP_IGUAL, "1: relanzado sin cambios: igual (%d)", savesd_last_dump.result);

    /* 2. Partidas restaura esa partida: el arranque siguiente no la pisa
     *    (lanzado otra vez, para que haya algo pendiente). */
    savesd_register("/Golden Sun.gba", h, 8 << 20, DB_FLA64, 0);
    CHECK(savesd_forget_cart("/Golden Sun.gba"), "2: olvidar");
    cart_fill(0x70);
    CHECK(savesd_dump_pending() == DUMP_NADA, "2: tras olvidar se volcó igual (%d)", savesd_last_dump.result);
    CHECK(first_byte("GBASYS/save/Golden Sun.fla") == 0x30, "2: la partida restaurada se pisó");

    /* 3. Un registery.dat que no es válido: no se sigue ni se toca, y sin
     *    registro propio no se vuelca nada. */
    fresh();
    put_stray_registry();
    cart_fill(0x20);
    CHECK(savesd_dump_pending() == DUMP_DUDOSO && !savesd_idle() && !exists("GBASYS/save/Otro Juego.srm"), "3: siguió a registery.dat (%d)", savesd_last_dump.result);
    hdr_of(h, "BPEE", "POKEMON EMER");
    savesd_register("/Pokemon Emerald.gba", h, 16 << 20, DB_FLA128, 1);
    CHECK(savesd_dump_pending() == DUMP_DUDOSO && !savesd_idle() && !exists("GBASYS/save/Pokemon Emerald.fla"), "3: volcado del propio");
    savesd_forget_cart("/Pokemon Emerald.gba");
    CHECK(stray_intact(), "3: se tocó registery.dat");

    /* 4. Olvidar otro juego no cambia nada; emulados a GBASYS/emusave. */
    fresh();
    hdr_of(h, "B8KE", "KIRBY");
    savesd_register("/Kirby.gba", h, 16 << 20, DB_SRM, 0);
    savesd_forget_cart("/Otro.gba");
    cart_fill(0x21);
    CHECK(savesd_dump_pending() == DUMP_OK && first_byte("GBASYS/save/Kirby.srm") == 0x21, "4: olvidar otro juego cambió el volcado");
    savesd_register_ex("/GB/Tetris.gb", h, 1 << 16, DB_SRM, 0, 1);
    cart_fill(0x22);
    CHECK(savesd_dump_pending() == DUMP_OK && first_byte("GBASYS/emusave/Tetris.srm") == 0x22, "4: emulado fuera de GBASYS/emusave (%d)", savesd_last_dump.result);

    /* 5. Tarjeta recién copiada: sin GBASYS/save ni SYSTEM/SLOT/MINI. */
    memset(disk, 0, sizeof disk);
    { static unsigned char work[4096]; f_mount(0, "", 0); f_mkfs("", &(MKFS_PARM){.fmt=FM_FAT32 | FM_SFD,.au_size=512}, work, sizeof work); f_mount(&fs, "", 1); }
    hdr_of(h, "AWRE", "ADVANCEWARS");
    CHECK(savesd_register("/Advance Wars.gba", h, 4 << 20, DB_FLA64, 0), "5: registrar sin carpetas");
    cart_fill(0x50);
    CHECK(savesd_dump_pending() == DUMP_OK && first_byte("GBASYS/save/Advance Wars.fla") == 0x50, "5: volcar sin carpetas (%d)", savesd_last_dump.result);

    /* 6. TIPOS.BIN */
    fresh();
    u8 db = 9, rtc = 9;
    hdr_of(h, "AXVE", "POKEMON RUBY");
    CHECK(!savesd_type_cached(h, 16 << 20, &db, &rtc), "6: acierto sin nada guardado");
    CHECK(savesd_type_store(h, 16 << 20, DB_FLA128, 1), "6: guardar");
    for (int k = 0; k < 40; k++) { unsigned char o[0xC0]; char c[5]; sprintf(c, "Z%03d", k); hdr_of(o, c, "OTRO"); savesd_type_store(o, 1 << 20, DB_SRM, 0); }
    CHECK(savesd_type_cached(h, 16 << 20, &db, &rtc) && db == DB_FLA128 && rtc == 1, "6: leer (%u, %u)", db, rtc);
    CHECK(!savesd_type_cached(h, 8 << 20, &db, &rtc), "6: otro tamaño es otro juego");
    { unsigned char o[0xC0]; hdr_of(o, "Z039", "OTRO"); CHECK(savesd_type_cached(o, 1 << 20, &db, &rtc) && db == DB_SRM, "6: el último de 41"); }

    /* 7. Ajustes por juego */
    u8 sv, rt;
    CHECK(!savesd_cfg_get("/Kirby.gba", &sv, &rt) && !sv && !rt, "7: sin ajustes");
    CHECK(savesd_cfg_set("/Kirby.gba", DB_FLA64, 1) && exists("SYSTEM/SLOT/MINI/ROMCFG/Kirby.cfg"), "7: guardar");
    CHECK(savesd_cfg_get("/Kirby.gba", &sv, &rt) && sv == DB_FLA64 && rt == 1, "7: leer");
    db = DB_SRM; rtc = 0; savesd_romcfg("/Kirby.gba", &db, &rtc);
    CHECK(db == DB_FLA64 && rtc == 1, "7: no mandan sobre la firma");
    CHECK(savesd_cfg_set("/Kirby.gba", 0, 0) && !exists("SYSTEM/SLOT/MINI/ROMCFG/Kirby.cfg"), "7: automático borra el fichero");
    CHECK(!exists("GBASYS/sys"), "7: se creó GBASYS/sys");

    /* 8. El volcado del arranque falla (Pokémon Esmeralda, 2026-10-09): la
     *    partida nueva sigue SÓLO en el cartucho. Relanzar ESE juego no la pisa
     *    con la vieja de la tarjeta; otro no se lanza; con la SD bien, se
     *    guarda antes de lanzar. Sin nada pendiente, no se toca nada. */
    fresh();
    hdr_of(h, "BPEE", "POKEMON EMER");
    CHECK(savesd_before_launch("/Pokemon.gba") == 0, "8: sin registro, lanzar como siempre");
    savesd_register("/Pokemon.gba", h, 16 << 20, DB_FLA128, 1);
    cart_fill(0x10);
    CHECK(savesd_dump_pending() == DUMP_OK && first_byte("GBASYS/save/Pokemon.fla") == 0x10, "8: primera partida (%d)", savesd_last_dump.result);
    CHECK(savesd_before_launch("/Pokemon.gba") == 0 && first_byte("GBASYS/save/Pokemon.fla") == 0x10, "8: nada pendiente: no toca nada");
    savesd_register("/Pokemon.gba", h, 16 << 20, DB_FLA128, 1);
    cart_fill(0x20);                             /* guardó dentro del juego */
    fail_writes = 1;
    CHECK(savesd_dump_pending() == DUMP_ESCRITURA, "8: con la SD fallando, el volcado tiene que fallar (%d)", savesd_last_dump.result);
    CHECK(!savesd_idle(), "8: con la partida sin guardar, otro juego se lanzó");
    CHECK(!savesd_idle(), "8: el mismo juego tiene que lanzarse SIN restaurar la vieja");
    fail_writes = 0;
    CHECK(first_byte("GBASYS/save/Pokemon.fla") == 0x10, "8: la de la tarjeta, intacta mientras fallaba");
    f_mount(0,"",0);f_mount(&fs,"",1);savesd_kreg_warn=0;
    CHECK(savesd_dump_pending()==DUMP_OK && savesd_idle(),"8: recovery after restarting the card");
    CHECK(first_byte("GBASYS/save/Pokemon.fla") == 0x20, "8: y antes se guardó la partida del cartucho");
    CHECK(!exists("GBASYS/save/Pokemon.fla.tmp"), "8: quedó el .tmp");

    printf("%s: partidas con el registro propio, %d comprobaciones (CARTUCHO.BIN, un registery.dat inválido intacto, TIPOS.BIN, ajustes por juego, volcado que falla)\n",
           fails ? "FALLO" : "OK", checks);
    return fails ? 1 : 0;
}
