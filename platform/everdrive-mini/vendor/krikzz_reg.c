/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* registery.dat del sistema de Krikzz, como dato (krikzz_reg.h).
 *
 * Por qué existe: los dos sistemas guardan la partida del último juego AL
 * ENCENDER, cada uno en el juego que recuerda su registro. Si se cambia de
 * sistema sin ese encendido, el otro escribía el cartucho encima de la partida
 * de otro juego (el suyo no tiene .bak). Warp Drive mantiene su registro al
 * día: al lanzar, lo apunta al juego lanzado; al arrancar, vuelca lo que él
 * dejó pendiente y lo da por hecho. La decisión de quién manda está en
 * savesd.c (savesd_dump_pending).
 *
 * Defensivo: sólo se escribe un registro con su tamaño y su CRC. La escritura
 * va a un .tmp, se relee y sólo entonces sustituye al registro, que pasa a
 * .bak. Si eso no se puede (sin sitio para el .tmp, o el .bak no se deja
 * sustituir), se reescriben los 368 B en su sitio: caben en un sector y no
 * piden espacio libre. Uno que exista con otro formato no se toca nunca. */
#include "krikzz_reg.h"
#include "fatfs/ff.h"

#define KREG_DIR   "GBASYS/sys"
#define KREG_FILE  KREG_DIR "/registery.dat"
#define KREG_TMP   KREG_DIR "/registery.tmp"
#define KREG_BAK   KREG_DIR "/registery.bak"
#define KREG_CRC   0x16C
#define KREG_FLAG  0x168
#define KREG_PATHMAX 0x143

static u8 kreg[KREG_SIZE];

static u32 crc32_of(const u8 *d, u32 n)
{
    u32 c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *d++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}
static u32  k_rd32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static void k_wr32(u8 *p, u32 v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

/* `path` a kreg. 1 válido; 0 no existe; -1 existe y no es válido. */
static int load_from(const char *path)
{
    FIL f;
    UINT n = 0;
    FRESULT r = f_open(&f, path, FA_READ);
    if (r == FR_NO_FILE || r == FR_NO_PATH) return 0;
    if (r != FR_OK) return -1;
    int ok = f_size(&f) == KREG_SIZE && f_read(&f, kreg, KREG_SIZE, &n) == FR_OK &&
             n == KREG_SIZE && k_rd32(kreg + KREG_CRC) == crc32_of(kreg, KREG_CRC);
    if(f_close(&f)!=FR_OK)ok=0;
    return ok ? 1 : -1;
}

int kreg_load(void)
{
    int st = load_from(KREG_FILE);
    if (st != 0) return st;
    /* No está. Si se fue la luz entre los dos renombrados de commit(), queda
     * el .tmp ya verificado, que es lo último que se quiso escribir: se
     * adopta. El .bak no: es un registro anterior, y si volviera parecería
     * nuevo (su CRC no es el que apunta CARTUCHO.BIN) y el arranque volcaría
     * el cartucho sobre su juego. Sin registro no se pierde nada: el sistema
     * de Krikzz lo rehace sin volcar. */
    if (load_from(KREG_TMP) == 1 && f_rename(KREG_TMP, KREG_FILE) == FR_OK) return load_from(KREG_FILE);
    return 0;
}

u32       kreg_crc(void)     { return k_rd32(kreg + KREG_CRC); }
int       kreg_pending(void) { return kreg[KREG_FLAG] || kreg[KREG_FLAG + 1]; }
u8        kreg_type(void)    { return kreg[0x15D]; }
u8        kreg_emu(void)     { return kreg[0x15F]; }
const u8 *kreg_path(void)    { return kreg; }

int kreg_is_reset(void)
{
    static const char d[] = "default-game.gba";
    for (int i = 0; i < (int)sizeof d; i++) if (kreg[i] != (u8)d[i]) return 0;
    return 1;
}

/* ¿Dice la tarjeta exactamente lo que hay en kreg? */
static int same_on_card(const char *path)
{
    FIL f;
    UINT n;
    u8 b[16];
    if (f_open(&f, path, FA_READ) != FR_OK) return 0;
    int same = f_size(&f) == KREG_SIZE;
    for (u32 o = 0; same && o < KREG_SIZE; o += sizeof b) {
        n = 0;
        if (f_read(&f, b, sizeof b, &n) != FR_OK || n != sizeof b) same = 0;
        for (u32 i = 0; same && i < sizeof b; i++) if (b[i] != kreg[o + i]) same = 0;
    }
    if(f_close(&f)!=FR_OK)same=0;
    return same;
}

/* kreg a `path`, entero, y releído. */
static int write_verified(const char *path, BYTE mode)
{
    FIL f;
    UINT n = 0;
    if (f_open(&f, path, mode) != FR_OK) return 0;
    FRESULT w = f_write(&f, kreg, KREG_SIZE, &n);
    FRESULT c = f_close(&f);
    return w == FR_OK && c == FR_OK && n == KREG_SIZE && same_on_card(path);
}

/* kreg, con su CRC, a la tarjeta. Primero .tmp verificado y el de antes a
 * .bak; si eso no se puede, en su sitio. */
static int commit(void)
{
    k_wr32(kreg + KREG_CRC, crc32_of(kreg, KREG_CRC));
    if (write_verified(KREG_TMP, FA_WRITE | FA_CREATE_ALWAYS)) {
        int had = f_stat(KREG_FILE, 0) == FR_OK;
        if (had) f_unlink(KREG_BAK);
        if ((!had || f_rename(KREG_FILE, KREG_BAK) == FR_OK) && f_rename(KREG_TMP, KREG_FILE) == FR_OK)
            return 1;
    }
    if(f_stat(KREG_FILE,0)!=FR_OK && f_stat(KREG_BAK,0)==FR_OK)f_rename(KREG_BAK,KREG_FILE);
    f_unlink(KREG_TMP);
    return 0; /* Never truncate the previous valid registry on a failed commit. */
}

int kreg_launch(const char *rompath, const u8 *hdr, u32 rom_bytes, u8 db, u8 rtc, int emu, u32 *crc)
{
    int st = kreg_load();
    *crc = st == 1 ? kreg_crc() : 0;
    if (st < 0) return KREG_SKIPPED;            /* otro formato: no se toca */
    if (st == 0) {                              /* como lo rehace su sistema */
        for (int i = 0; i < KREG_SIZE; i++) kreg[i] = 0;
        kreg[0x166] = 1;
        f_mkdir("GBASYS");
        f_mkdir(KREG_DIR);
    }
    int k = 0;
    for (; k < KREG_PATHMAX && rompath[k]; k++) kreg[k] = (u8)rompath[k];
    for (; k < 0x144; k++) kreg[k] = 0;
    for (int i = 0; i < 4; i++)  kreg[0x144 + i] = hdr ? hdr[0xAC + i] : 0;
    k_wr32(kreg + 0x148, rom_bytes);
    kreg[0x14C] = hdr ? hdr[0xB0] : 0;
    kreg[0x14D] = hdr ? hdr[0xB1] : 0;
    for (int i = 0; i < 12; i++) kreg[0x14E + i] = hdr ? hdr[0xA0 + i] : 0;
    kreg[0x15A] = 0; kreg[0x15B] = 0;
    kreg[0x15C] = hdr ? hdr[0xBD] : 0;
    kreg[0x15D] = db;
    kreg[0x15E] = rtc ? 1 : 0;
    kreg[0x15F] = (u8)(emu ? 1 : 0);
    kreg[KREG_FLAG] = 1; kreg[KREG_FLAG + 1] = 0;
    if (commit()) { *crc = kreg_crc(); return KREG_NAMED; }
    *crc = kreg_load() == 1 ? kreg_crc() : 0;   /* lo que haya quedado */
    return KREG_FAILED;
}

int kreg_clear(void)
{
    kreg[KREG_FLAG] = 0; kreg[KREG_FLAG + 1] = 0;
    if (commit()) return 1;
    kreg_load();                                /* kreg vuelve a ser lo que hay en la tarjeta */
    return 0;
}
