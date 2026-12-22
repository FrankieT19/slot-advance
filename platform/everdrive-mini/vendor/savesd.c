/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "savesd.h"
#include "fatfs/ff.h"
#include "cart/cart.h"
#include "savexfer.h"
#include "savetype.h"
#include "boottime.h"
#include "krikzz_reg.h"

int storage_write_batch(int on);         /* storage_ed.c: escrituras en un solo flujo */


#define SAVE_DIR  "GBASYS/save/"

/* savesd_buf aliases pReadCache in the Mini linker script. */

u8 savesd_bi_type(u8 db)
{
    switch (db) {
    case DB_EEP:    return CART_SAVE_EEPROM;
    case DB_SRM:    return CART_SAVE_SRAM;
    case DB_FLA64:  return CART_SAVE_FLASH64;
    case DB_FLA128: return CART_SAVE_FLASH128;
    default:        return 0;
    }
}

u32 savesd_size_of(u8 db)
{
    switch (db) {
    case DB_EEP:    return 8192;     /* 8 K cubre también los de 512 B */
    case DB_SRM:    return 32768;
    case DB_FLA64:  return 65536;
    case DB_FLA128: return 131072;
    default:        return 0;
    }
}

/* ---------------- WARPDRIVE/SISTEMA/TIPOS.BIN: cómo guarda cada juego ----------------
 *
 * Lo dice la firma del SDK dentro de la ROM (savetype.c), que se busca
 * recorriéndola entera la primera vez que se lanza (loader.c). El resultado se
 * apunta aquí para no volver a recorrerla. Desde el 2026-10-07 sustituye al
 * bram-db.dat de Krikzz y a la lista de juegos con reloj de everdrive-cfw:
 * Warp Drive no usa nada de nadie.
 *
 * Registros de 12 bytes: código (cabecera 0xAC, 4), complemento (0xBD),
 * versión (0xBC), tipo (DB_*), reloj, y el tamaño de la ROM (u32). Con el
 * código solo no basta: una traducción o un hack llevan el mismo. */
#define SYS_DIR    "/SYSTEM/SLOT/MINI"
#define TYPES_FILE SYS_DIR "/TIPOS.BIN"
#define TREC 12

static void trec_key(u8 *r, const u8 *hdr, u32 rom_bytes)
{
    for (int i = 0; i < 4; i++) r[i] = hdr[0xAC + i];
    r[4] = hdr[0xBD]; r[5] = hdr[0xBC];
    r[8] = (u8)rom_bytes; r[9] = (u8)(rom_bytes >> 8); r[10] = (u8)(rom_bytes >> 16); r[11] = (u8)(rom_bytes >> 24);
}

int savesd_type_cached(const u8 *hdr, u32 rom_bytes, u8 *db, u8 *rtc)
{
    u8 key[TREC], rec[TREC * 32];
    trec_key(key, hdr, rom_bytes);
    FIL f;
    UINT got = 0;
    if (f_open(&f, TYPES_FILE, FA_READ) != FR_OK) return 0;
    int hit = 0;
    while (!hit && f_read(&f, rec, sizeof rec, &got) == FR_OK && got >= TREC) {
        for (UINT i = 0; i + TREC <= got; i += TREC) {
            int k = 0;
            while (k < TREC && (k == 6 || k == 7 || rec[i + k] == key[k])) k++;
            if (k == TREC && rec[i + 6] >= DB_EEP && rec[i + 6] <= DB_FLA128) {
                *db = rec[i + 6]; *rtc = rec[i + 7] ? 1 : 0; hit = 1; break;
            }
        }
        if (got < sizeof rec) break;
    }
    f_close(&f);
    return hit;
}

int savesd_type_store(const u8 *hdr, u32 rom_bytes, u8 db, u8 rtc)
{
    u8 r[TREC];
    trec_key(r, hdr, rom_bytes);
    r[6] = db; r[7] = rtc ? 1 : 0;
    FIL f;
    UINT wr = 0;
    f_mkdir(SYS_DIR);
    if (f_open(&f, TYPES_FILE, FA_WRITE | FA_OPEN_APPEND) != FR_OK) return 0;
    FRESULT e = f_write(&f, r, TREC, &wr);
    f_close(&f);
    return e == FR_OK && wr == TREC;
}

u8 savesd_rank_to_db(u8 rank)
{
    switch (rank) {
    case RANK_F128: return DB_FLA128;
    case RANK_FL64: return DB_FLA64;
    case RANK_EEP:  return DB_EEP;
    default:        return DB_SRM;      /* sin firma: SRAM, lo más inocuo */
    }
}

/* GBASYS/save/<nombre de la ROM sin extensión><ext>, como lo nombra el OS:
 * «<juego> (<región>).gba» -> «<juego> (<región>).fla». */
/* Juegos emulados (Game Boy, NES, Master System...): sus partidas van en
 * GBASYS/emusave/, como las guarda el OS de Krikzz. */
int savesd_read_error;
static int save_emu;

static int save_path_for(const char *rompath, u8 db, char *out, int cap)
{
    const char *ext = db == DB_EEP ? ".eep" : db == DB_SRM ? ".srm" : ".fla";
    const char *dir = save_emu ? "GBASYS/emusave/" : SAVE_DIR;
    const char *base = rompath;
    for (const char *s = rompath; *s; s++) if (*s == '/') base = s + 1;
    const char *dot = 0;
    for (const char *s = base; *s; s++) if (*s == '.') dot = s;
    if (!dot) for (dot = base; *dot; dot++) { }

    int p = 0;
    for (const char *s = dir; *s; s++) { if (p >= cap - 1) return 0; out[p++] = *s; }
    for (const char *s = base; s < dot; s++) { if (p >= cap - 1) return 0; out[p++] = *s; }
    for (const char *s = ext; *s; s++)      { if (p >= cap - 1) return 0; out[p++] = *s; }
    out[p] = 0;
    return 1;
}

/* Ajustes por juego (Opciones del juego), en WARPDRIVE/JUEGOS/<rom>.cfg:
 * "WDJ1", tipo de guardado (0 = el de la firma) y reloj (1 = encendido).
 * Mandan sobre la firma. Formato propio desde el 2026-10-07 (antes el romcfg
 * del OS de Krikzz). */
int savesd_cfg_path(const char *rompath, char *out, int cap)
{
    const char *base = rompath;
    for (const char *s = rompath; *s; s++) if (*s == '/') base = s + 1;
    const char *dot = 0;
    for (const char *s = base; *s; s++) if (*s == '.') dot = s;
    if (!dot) for (dot = base; *dot; dot++) { }
    static const char dir[] = "SYSTEM/SLOT/MINI/ROMCFG/", ext[] = ".cfg";
    int p = 0;
    for (const char *s = dir; *s; s++) { if (p >= cap - 1) return 0; out[p++] = *s; }
    for (const char *s = base; s < dot; s++) { if (p >= cap - 1) return 0; out[p++] = *s; }
    for (const char *s = ext; *s; s++)      { if (p >= cap - 1) return 0; out[p++] = *s; }
    out[p] = 0;
    return 1;
}

static char cfg_buf[300];               /* una para las dos: la EWRAM va justa */

int savesd_cfg_get(const char *rompath, u8 *save, u8 *rtc)
{
    char *path = cfg_buf;
    u8 e[6];
    UINT got = 0;
    *save = 0; *rtc = 0;
    if (!savesd_cfg_path(rompath, path, sizeof cfg_buf)) return 0;
    FIL f;
    if (f_open(&f, path, FA_READ) != FR_OK) return 0;
    f_read(&f, e, sizeof e, &got);
    f_close(&f);
    if (got < sizeof e || e[0] != 'W' || e[1] != 'D' || e[2] != 'J' || e[3] != '1') return 0;
    *save = e[4] <= DB_FLA128 ? e[4] : 0;
    *rtc = e[5] ? 1 : 0;
    return 1;
}

int savesd_cfg_set(const char *rompath, u8 save, u8 rtc)
{
    char *path = cfg_buf;
    if (!savesd_cfg_path(rompath, path, sizeof cfg_buf)) return 0;
    if (!save && !rtc) { f_unlink(path); return 1; }      /* todo automático: sin fichero */
    f_mkdir("SYSTEM/SLOT/MINI/ROMCFG");
    u8 e[6] = { 'W', 'D', 'J', '1', save, (u8)(rtc ? 1 : 0) };
    FIL f;
    UINT wr = 0;
    if (f_open(&f, path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return 0;
    FRESULT r = f_write(&f, e, sizeof e, &wr);
    f_close(&f);
    return r == FR_OK && wr == sizeof e;
}

void savesd_romcfg(const char *rompath, u8 *db, u8 *rtc)
{
    u8 sv, rt;
    if (!savesd_cfg_get(rompath, &sv, &rt)) return;
    if (rt) *rtc = 1;
    if (sv) *db = sv;
}

u32 savesd_prepare(const char *rompath, u8 db) { save_emu = 0; return savesd_prepare_ex(rompath, db, 0); }

u32 savesd_prepare_ex(const char *rompath, u8 db, int emu)
{
    save_emu=emu;savesd_read_error=0;
    u32 full=savesd_size_of(db);if(!full)return 0;
    for(u32 i=0;i<SAVE_BUF_MAX;i++)savesd_buf[i]=0xff;
    char path[300];if(!save_path_for(rompath,db,path,sizeof path)){savesd_read_error=1;return 0;}
    FIL f;UINT got=0;FRESULT r=f_open(&f,path,FA_READ);
    if(r==FR_NO_FILE || r==FR_NO_PATH)return full;
    if(r!=FR_OK){savesd_read_error=1;return 0;}
    u32 size=(u32)f_size(&f);
    if(!size || size>full || (db==DB_EEP && size!=512 && size!=8192))savesd_read_error=1;
    if(!savesd_read_error && (f_read(&f,savesd_buf,size,&got)!=FR_OK || got!=size))savesd_read_error=1;
    if(f_close(&f)!=FR_OK)savesd_read_error=1;
    return savesd_read_error?0:db==DB_EEP?size:full;
}

#define OWN_FILE  SYS_DIR "/CARTUCHO.BIN"
#define OWN_SIZE  0x154
#define OWN_PATH  0x00C
#define OWN_CRC   0x150

static u8 reg[OWN_SIZE];

static u32 crc32_calc(const u8 *d, u32 n)
{
    u32 c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *d++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}

static u32 rd32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static void wr32(u8 *p, u32 v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

/* El registro, en reg. 1 si es válido. */
static int own_read_from(const char *path,u8 *out)
{
    FIL f;UINT n=0;FRESULT r=f_open(&f,path,FA_READ);
    if(r==FR_NO_FILE || r==FR_NO_PATH)return 0;
    if(r!=FR_OK)return -1;
    int ok=f_size(&f)==OWN_SIZE && f_read(&f,out,OWN_SIZE,&n)==FR_OK && n==OWN_SIZE &&
        out[0]=='W' && out[1]=='D' && out[2]=='C' && out[3]=='1' && rd32(out+OWN_CRC)==crc32_calc(out,OWN_CRC);
    if(f_close(&f)!=FR_OK)ok=0;return ok?1:-1;
}
static int own_error;
static int own_read(void)
{
    own_error=0;int st=own_read_from(OWN_FILE,reg);
    if(!st && own_read_from(OWN_FILE ".tmp",reg)==1){
        if(f_rename(OWN_FILE ".tmp",OWN_FILE)!=FR_OK){own_error=1;return 0;}
        st=1;
    }
    if(st!=1){
        own_error=st<0 || f_stat(OWN_FILE ".bak",0)==FR_OK;
        return 0;
    }
    reg[OWN_PATH+0x143]=0;return 1;
}

#define OWN_KC_OK  0x80                /* en reg[6]: reg+8 lleva el CRC de registery.dat */
#define OWN_KNAMED 0x40                /* en reg[6]: registery.dat nombra este lanzamiento */

/* 1 si no se pudo escribir registery.dat (al lanzar o al volcar): el arranque
 * y el cargador avisan de que no se cambie de sistema. */
int savesd_kreg_warn;

#ifdef BACKEND_ED
/* Los avisos viven aquí, en la cola de la imagen, y no en main.c ni en el
 * cargador: el arranque no tiene sitio que regalar. */
#include "prefs.h"
void loader_mark(const char *what);

const char *savesd_kreg_text(int line)
{
    if (line == 5)                                      /* el cargador no lanza: LOAD_ERR_PENDING */
        return TR("Antes guarda la ultima partida: revisa la SD", "Store the last save first: check the SD");
    if (!(savesd_kreg_warn & KWARN_ESCRITURA))         /* sólo la subida desde 1.0 (DUMP_AMBIGUO) */
        switch (line) {
        case 0:  return TR("Krikzz dejo esta partida pendiente:", "The Krikzz OS left this save pending:");
        case 1:  return savesd_last_dump.name;
        default: return TR("No la copie: podria ser de otro juego.", "Not copied: it may belong to another game.");
        }
    switch (line) {
    case 0:  return TR("No pude actualizar el registro de Krikzz", "Could not update the Krikzz OS record");
    case 1:  return "GBASYS/sys/registery.dat";
    default: return TR("No cambies de sistema por ahora.", "Do not switch OS for now.");
    }
}

/* El cargador volvió sin lanzar (`rompath` ya registrado): el cartucho sigue
 * con lo que tenía, ya volcado al arrancar, así que ningún registro puede
 * decir este juego, o el próximo arranque de cualquiera de los dos sistemas
 * volcaría eso encima de su partida. Pero blast() puede volver con
 * LOAD_ERR_READ a mitad de la copia, con parte del juego ya encima del
 * firmware: entonces no se toca la tarjeta. La copia empieza en el byte 0 y
 * pisa la cabecera, así que si nuestro título sigue en 0xA0, no se escribió
 * nada. */
void savesd_launch_failed(const char *rompath)
{
    const volatile u32 *h = (const volatile u32 *)0x080000A0;   /* «WARP DRIVE  » */
    if (h[0] == 0x50524157u && h[1] == 0x49524420u && h[2] == 0x20204556u)
        savesd_forget_cart(rompath);
}

void savesd_kreg_warn_launch(void)
{
    if (!(savesd_kreg_warn & KWARN_ESCRITURA)) return;
    for (int m = 0; m < 2; m++) {
        loader_mark(m ? TR("Juega, pero no cambies de sistema", "Play, but do not switch OS")
                      : TR("No pude escribir el registro de Krikzz", "Could not write the Krikzz OS record"));
        for (int f = 0; f < 100; f++) {               /* ~1,7 s */
            while (*(volatile unsigned short *)0x04000006 >= 160) { }
            while (*(volatile unsigned short *)0x04000006 < 160) { }
        }
    }
}
#endif

/* reg, con su CRC, a la tarjeta. */
static int own_flush(void)
{
    static u8 check[OWN_SIZE];
    wr32(reg+OWN_CRC,crc32_calc(reg,OWN_CRC));
    f_mkdir("/SYSTEM");f_mkdir("/SYSTEM/SLOT");f_mkdir(SYS_DIR);
    int st=own_read_from(OWN_FILE,check);
    if(st<0)return 0;
    FIL f;UINT n=0;
    if(f_open(&f,OWN_FILE ".tmp",FA_WRITE|FA_CREATE_ALWAYS)!=FR_OK)return 0;
    FRESULT r=f_write(&f,reg,OWN_SIZE,&n),close=f_close(&f);
    if(r!=FR_OK || close!=FR_OK || n!=OWN_SIZE || own_read_from(OWN_FILE ".tmp",check)!=1)return 0;
    for(unsigned i=0;i<OWN_SIZE;i++)if(check[i]!=reg[i])return 0;
    if(st==1){
        if(f_stat(OWN_FILE ".bak",0)==FR_OK && f_unlink(OWN_FILE ".bak")!=FR_OK)return 0;
        if(f_rename(OWN_FILE,OWN_FILE ".bak")!=FR_OK)return 0;
    }
    if(f_rename(OWN_FILE ".tmp",OWN_FILE)!=FR_OK){if(st==1)f_rename(OWN_FILE ".bak",OWN_FILE);return 0;}
    return 1;
}

static int own_write(int state, const char *rompath, u8 db, u8 rtc, int emu, u32 kc, int named)
{
    for (int i = 0; i < OWN_SIZE; i++) reg[i] = 0;
    reg[0] = 'W'; reg[1] = 'D'; reg[2] = 'C'; reg[3] = '1';
    reg[4] = (u8)state; reg[5] = db; reg[7] = (u8)(emu ? 1 : 0);
    reg[6] = (u8)((rtc ? 1 : 0) | OWN_KC_OK | (named ? OWN_KNAMED : 0));
    wr32(reg + 8, kc);
    for (int k = 0; k < 0x143 && rompath && rompath[k]; k++) reg[OWN_PATH + k] = (u8)rompath[k];
    return own_flush();
}

static int str_same(const char *a, const u8 *b)
{
    int i = 0;
    for (; a[i]; i++) if ((u8)a[i] != b[i]) return 0;
    return b[i] == 0;
}

int savesd_register(const char *rompath, const u8 *hdr, u32 rom_bytes, u8 db, u8 rtc)
{
    return savesd_register_ex(rompath, hdr, rom_bytes, db, rtc, 0);
}

int savesd_register_ex(const char *rompath, const u8 *hdr, u32 rom_bytes, u8 db, u8 rtc, int emu)
{
    /* Primero el de Krikzz y luego el propio, con el CRC con que quedó aquél:
     * si se apaga entre los dos, el arranque sigue a registery.dat, que ya
     * dice este juego. */
    u32 kc;
    int k = kreg_launch(rompath, hdr, rom_bytes, db, rtc, emu, &kc);
    savesd_kreg_warn = k == KREG_FAILED ? KWARN_ESCRITURA : 0;
    int own=own_write(1, rompath, db, rtc, emu, kc, k == KREG_NAMED);
    return own && k==KREG_NAMED;
}

/* ---------------- E8: el volcado al arrancar, cuando somos el OS ----------------
 *
 * Lo que hacía el OS de Krikzz y ahora nos toca: al encender, la memoria de
 * guardado del cartucho pertenece al juego que dice CARTUCHO.BIN. Se vuelca
 * a SU fichero de GBASYS/save/ antes de que nada pueda tocarla.
 *
 * Cada guarda existe porque una partida perdida no se recupera:
 *   - volcado uniforme (todo 0xFF o 0x00): no se escribe; es un chip vacío o
 *     una lectura fallida, y en ambos casos machacaría una partida buena;
 *   - igual al fichero: no se escribe, y así el .bak conserva la generación
 *     anterior de verdad en vez de rotar copias idénticas en cada arranque;
 *   - escritura en .tmp, verificada entera, y sólo entonces sustituye; el
 *     fichero anterior pasa a .bak. */
savesd_dump_t savesd_last_dump;

static u8 cmp_chunk[512];

/* ¿Coincide el fichero con los `len` primeros bytes de savesd_buf? */
static int file_equals_buf(const char *path, u32 len)
{
    FIL f;
    if (f_open(&f, path, FA_READ) != FR_OK) return 0;
    int same = (u32)f_size(&f) == len;
    for (u32 off = 0; same && off < len; off += sizeof cmp_chunk) {
        UINT n = 0, want = (len - off) < sizeof cmp_chunk ? (UINT)(len - off) : sizeof cmp_chunk;
        if (f_read(&f, cmp_chunk, want, &n) != FR_OK || n != want) { same = 0; break; }
        for (UINT i = 0; i < n; i++) if (cmp_chunk[i] != savesd_buf[off + i]) { same = 0; break; }
    }
    if(f_close(&f)!=FR_OK)same=0;
    return same;
}

static char dump_rom[0x144];             /* estáticos: la pila vive en IWRAM */

/* EEPROM: SE VUELCA DESDE SU COPIA EN LA SRAM (2026-10-08).
 * Con DK1 y DKC2, la lectura serie al arrancar devolvía basura (ceros, o algo
 * distinto en cada lectura) y el volcado la escribía encima del .eep: el
 * juego guardaba bien y la partida se perdía al apagar.
 *
 * El FPGA guarda la EEPROM emulada en la SRAM del cartucho, UN BIT POR BYTE:
 * el bit 0 de cada byte (0xFE o 0xFF), el bit más alto de cada byte de datos
 * primero. 512 B de EEPROM ocupan 4096 bytes de SRAM; 8 KB, los 64 KB del
 * banco 0. El tamaño: si los bytes 4096..8191 están en blanco, es de 512
 * (docs/HARDWARE-EVERDRIVE.md §3). Comprobado en la consola con la partida
 * nueva de DK1: misma estructura que la de DKC2.
 *
 * Si algún byte no es 0xFE/0xFF, aquello no es una EEPROM: no se toca la
 * partida y el volcado sigue pendiente. Registro de cada volcado en
 * WARPDRIVE/SISTEMA/EEPROM.TXT, sólo con make hw DEV_LOG=1. */
#if defined(BACKEND_ED) && defined(DEV_LOG)
static int put_hex(char *o, u32 v, int digits)
{
    for (int k = digits - 1; k >= 0; k--, v >>= 4) o[k] = "0123456789ABCDEF"[v & 15];
    return digits;
}
#endif

static int eep_dump(u32 *plen, int sized)
{
    u8 *raw = savesd_buf;               /* 64 KB de copia; se descodifica encima */
    savexfer_eeprom_shadow(raw, 65536);
    if (!sized) {                       /* sin .eep: 512 B si más allá del bit 4096 está en blanco */
        u32 i = 4096;
        while (i < 65536 && raw[i] == 0xFF) i++;
        *plen = i < 65536 ? 8192 : 512;
    }
    u32 len = *plen, bad = 0;
    for (u32 i = 0; i < len * 8; i++) if ((raw[i] | 1) != 0xFF) bad++;
    for (u32 j = 0; j < len; j++) {     /* en el sitio: el byte j sale de raw[8j..8j+7], j <= 8j */
        u32 v = 0;
        for (u32 k = 0; k < 8; k++) v = (v << 1) | (raw[j * 8 + k] & 1);
        raw[j] = (u8)v;
    }
#if defined(BACKEND_ED) && defined(DEV_LOG)
    {
        FIL d; UINT dw;
        static char ln[96];
        int p = 0;
        ln[p++] = 'L'; p += put_hex(ln + p, len, 4);
        ln[p++] = ' '; ln[p++] = 'M'; p += put_hex(ln + p, bad, 5);
        ln[p++] = ' '; ln[p++] = 'C'; p += put_hex(ln + p, crc32_calc(raw, len), 8);
        ln[p++] = ' ';
        for (int k = 0; dump_rom[k] && p < (int)sizeof ln - 2; k++) ln[p++] = dump_rom[k];
        ln[p++] = '\n';
        f_mkdir("/SYSTEM/SLOT"); f_mkdir(SYS_DIR);
        if (f_open(&d, SYS_DIR "/EEPROM.TXT", FA_WRITE | FA_OPEN_APPEND) == FR_OK) { f_write(&d, ln, (UINT)p, &dw); f_close(&d); }
    }
#endif
    return bad == 0;
}

static void with_ext(const char *path, const char *ext, char *out, int cap)
{
    int p = 0;
    for (const char *s = path; *s && p < cap - 5; s++) out[p++] = *s;
    for (const char *s = ext; *s && p < cap - 1; s++) out[p++] = *s;
    out[p] = 0;
}


/* Vuelca la memoria del cartucho a la partida de dump_rom (tipo db). */
static int dump_game(u8 db)
{
    savesd_dump_t *r = &savesd_last_dump;
    static char path[300], tmp[310], bak[310];
    const char *rompath = dump_rom;
    FIL f;
    {   /* nombre corto para la pantalla de sistema */
        const char *b = rompath;
        for (const char *s = rompath; *s; s++) if (*s == '/') b = s + 1;
        int q = 0;
        while (b[q] && q < (int)sizeof r->name - 1) { r->name[q] = b[q]; q++; }
        r->name[q] = 0;
    }
    r->db = db;
    if (db == DB_NONE || db > DB_FLA128) return r->result = DUMP_NADA;

    if (!save_path_for(rompath, db, path, sizeof path)) return r->result = DUMP_ESCRITURA;

    /* Cuánto leer. EEPROM: lo que mida su fichero (512 u 8192, lo decidió
     * quien lo creó); sin fichero, lo que diga su copia en SRAM (eep_dump). */
    u32 len = savesd_size_of(db);
    int sized = 0;
    if (db == DB_EEP && f_open(&f, path, FA_READ) == FR_OK) {
        u32 sz = (u32)f_size(&f);
        f_close(&f);
        if (sz == 512 || sz == 8192) { len = sz; sized = 1; }
    }
    r->len = len;

    if (db == DB_EEP) {
        int trusted = eep_dump(&len, sized);
        r->len = len;
        if (!trusted) return r->result = DUMP_DUDOSO;
    } else
        savexfer_from_cart(savesd_bi_type(db), savesd_buf, len);
    bt_dump_step(BTD_CART);

    u32 not_ff = 0, not_00 = 0;
    for (u32 i = 0; i < len; i++) {
        if (savesd_buf[i] != 0xFF) not_ff++;
        if (savesd_buf[i] != 0x00) not_00++;
    }
    r->nonff = not_ff;
    if ((not_ff < not_00 ? not_ff : not_00) <= 8) return r->result = DUMP_VACIO;

    int same = file_equals_buf(path, len);
    bt_dump_step(BTD_CMP);
    if (same) return r->result = DUMP_IGUAL;

    with_ext(path, ".tmp", tmp, sizeof tmp);
    with_ext(path, ".bak", bak, sizeof bak);

    if (f_open(&f, tmp, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) {
        /* Tarjeta recién preparada: aún no hay carpeta de partidas. */
        f_mkdir("GBASYS");
        f_mkdir(save_emu ? "GBASYS/emusave" : "GBASYS/save");
        if (f_open(&f, tmp, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return r->result = DUMP_ESCRITURA;
    }
    /* La copia, en tanda: un solo flujo de escritura (storage_write_batch). Se
     * relee entera antes de sustituir nada: si algo saliera mal, la partida de
     * antes sigue intacta y el volcado queda pendiente para el próximo arranque. */
    UINT wr = 0;
    storage_write_batch(1);
    FRESULT wres = f_write(&f, savesd_buf, len, &wr);
    FRESULT cres = f_close(&f);
    int bres = storage_write_batch(0);
    bt_dump_step(BTD_WRITE);
    int good = wres == FR_OK && cres == FR_OK && !bres && wr == len && file_equals_buf(tmp, len);
    bt_dump_step(BTD_VERIFY);
    if (!good) {
        f_unlink(tmp);
        return r->result = DUMP_ESCRITURA;
    }

    /* La anterior (.bak) sólo rota si HAY una actual que pasar a anterior.
     * Antes se borraba siempre: tras «Borrar partida» (la actual pasa a .bak)
     * y jugar un rato, este volcado borraba el .bak —la partida que el usuario
     * quería poder recuperar— y no ponía nada en su lugar. Visto con Kirby,
     * 2026-09-24. */
    FILINFO fi;
    int moved = 0;
    if (f_stat(path, &fi) == FR_OK) {
        f_unlink(bak);
        moved = f_rename(path, bak) == FR_OK;
    }
    FRESULT nres = f_rename(tmp, path);
    bt_dump_step(BTD_RENAME);
    if (nres != FR_OK) {
        /* La partida de antes, a su sitio: que el juego no se quede sin ella.
         * La copia nueva sigue en el .tmp y el volcado, pendiente. */
        if (moved) f_rename(bak, path);
        return r->result = DUMP_RENOMBRE;
    }
    return r->result = DUMP_OK;
}


/* ¿De quién es lo que hay en el cartucho? De quien lanzó el último juego.
 *
 * registery.dat «es nuevo» si no es el que dejó Warp Drive la última vez
 * (CARTUCHO.BIN, 0x008): sólo entonces cuenta su marca de pendiente. Uno que
 * Warp Drive no pudo reescribir sigue diciendo lo de antes, y eso ya está
 * atendido: seguirlo volcaría el cartucho sobre otro juego.
 *
 *   - Warp Drive tiene algo pendiente y registery.dat no es nuevo, o no lo
 *     hay: el de CARTUCHO.BIN.
 *   - Lo tiene y registery.dat es nuevo: arrancó el sistema de Krikzz
 *     después. Si su juego guarda (tipo 1..4), manda el suyo. Si no guarda,
 *     no cargó nada en el cartucho: si el registro nombraba nuestro
 *     lanzamiento, Krikzz ya volcó lo nuestro al arrancar y no hay nada que
 *     hacer; si no lo nombraba (no se pudo escribir, o era de otro formato),
 *     lo que hay sigue siendo lo nuestro. Igual si es el que rehace él
 *     («default-game.gba»).
 *   - Sólo registery.dat (nuevo) tiene algo pendiente: el suyo.
 *
 * Después no queda nada pendiente: se baja su marca y CARTUCHO.BIN apunta el
 * registery.dat que queda, aunque no se haya podido reescribir (entonces,
 * aviso). Si falló al escribir la partida, sigue pendiente: se reintenta en
 * el próximo arranque. */
static void settle(int k)
{
    int ok = 1;
    if (k && kreg_pending()) ok = kreg_clear();
    if (!ok) savesd_kreg_warn |= KWARN_ESCRITURA;
    if(!own_write(0, 0, 0, 0, 0, k ? kreg_crc() : 0, 0))savesd_kreg_warn|=KWARN_ESCRITURA;
}

int savesd_dump_pending(void)
{
    savesd_dump_t *r = &savesd_last_dump;
    r->result = DUMP_NADA; r->db = 0; r->len = 0; r->nonff = 0; r->name[0] = 0;
    int w    = own_read();
    int wp   = w && reg[4] == 1;
    int seen = w && (reg[6] & OWN_KC_OK);
    int named = seen && (reg[6] & OWN_KNAMED);
    u32 kc   = seen ? rd32(reg + 8) : 0;
    int ks=kreg_load();
    if(own_error || ks<0)return r->result=DUMP_DUDOSO;
    int k=ks==1;
    int knew = k && !(seen && kreg_crc() == kc);
    int kp   = knew && kreg_pending();
    if (w && !seen && !wp && kp) {
        /* CARTUCHO.BIN de Warp Drive 1.0 (sin el CRC de registery.dat) y
         * registery.dat pendiente: puede ser de antes de instalar 1.0 (el
         * cartucho tiene otra cosa) o de un juego lanzado con Krikzz después
         * (el cartucho es suyo). No hay manera de saberlo: no se copia nada,
         * se baja su marca para que Krikzz tampoco lo haga, y se avisa una vez
         * (después ya no es nuevo). Antes perder esa última sesión que
         * escribir el cartucho sobre la partida de otro juego. */
        const u8 *b = kreg_path();
        for (const u8 *q = b; *q; q++) if (*q == '/') b = q + 1;
        int i = 0;
        while (b[i] && i < (int)sizeof r->name - 1) { r->name[i] = (char)b[i]; i++; }
        r->name[i] = 0;
        settle(k);
        savesd_kreg_warn |= KWARN_AMBIGUO;
        return r->result = DUMP_AMBIGUO;
    }
    if (!wp && !kp) {
        /* Nada que volcar. Si registery.dat sigue pendiente de algo ya
         * atendido (no se pudo reescribir), se reintenta bajar la marca. */
        if (k && kreg_pending()) settle(k);
        return r->result = w ? DUMP_NADA : DUMP_SIN_REGISTRO;
    }
    bt_dump_step(BTD_START);

    int use_k = !wp, skip = 0;
    if (wp && seen && knew) {
        if (kreg_type() >= DB_EEP && kreg_type() <= DB_FLA128) use_k = 1;
        else if (named && !kreg_is_reset()) skip = 1;
    }
    const u8 *src = use_k ? kreg_path() : reg + OWN_PATH;
    u8 db = use_k ? kreg_type() : reg[5];
    save_emu = use_k ? kreg_emu() != 0 : reg[7] != 0;   /* emulado: GBASYS/emusave/ */
    int n = 0;
    for (; n < 0x143 && src[n]; n++) dump_rom[n] = (char)src[n];
    dump_rom[n] = 0;
    int res = skip ? DUMP_NADA : dump_game(db);
    if (res == DUMP_OK || res == DUMP_IGUAL || res == DUMP_VACIO || res == DUMP_NADA) settle(k);
    bt_dump_step(BTD_REG);
    return r->result = res;
}

/* Pokémon Esmeralda en la consola, 2026-10-09: el volcado del arranque falló
 * (aviso naranja «No pude guardar la última partida»), se relanzó el MISMO
 * juego y su restauración devolvió al cartucho la partida vieja de la SD, encima
 * de la nueva que sólo estaba allí. Ahora, antes de lanzar, se reintenta el
 * volcado; si sigue fallando, el mismo juego se lanza sin restaurar (como hace
 * el sistema de Krikzz con su marca de pendiente) y otro no se lanza.
 *
 * Se decide con lo que recuerda la RAM (savesd_last_dump y dump_rom, del
 * volcado que falló), no releyendo la tarjeta: una SD que no deja escribir
 * tampoco deja leer el registro, y el reintento diría «sin registro» y dejaría
 * lanzar cualquier cosa (tools/sinkrikzztest.c, 8). Si el volcado del arranque
 * fue bien, que es lo normal, aquí no se toca la tarjeta. Una EEPROM «dudosa»
 * no es una partida que proteger; «nada pendiente» con el registro leído
 * (Partidas lo olvidó a propósito) tampoco. */
int savesd_before_launch(const char *rompath)
{
    const int was = savesd_last_dump.result;
    if (was != DUMP_ESCRITURA && was != DUMP_RENOMBRE) return 0;
    const int d = savesd_dump_pending();
    if (d != DUMP_ESCRITURA && d != DUMP_RENOMBRE && d != DUMP_SIN_REGISTRO) return 0;   /* ya está a salvo */
    savesd_last_dump.result = was;      /* sigue sin guardarse: que el próximo intento lo sepa */
    return str_same(rompath, (const u8 *)dump_rom) ? 1 : -1;
}

/* Tras restaurar o borrar la partida de `rompath` desde Partidas: si algún
 * registro (el propio o el de Krikzz) apunta a ese juego con algo pendiente,
 * ya no queda nada que volcar (el arranque ya volcó lo que hubiera). Si no,
 * el próximo arranque, de cualquiera de los dos sistemas, volcaría lo que
 * queda en el cartucho encima del fichero recién cambiado. */
int savesd_forget_cart(const char *rompath)
{
    int w = own_read();
    int k = kreg_load() == 1;
    u32 before = k ? kreg_crc() : 0;
    int ok = 1;
    if (k && kreg_pending() && str_same(rompath, kreg_path())) ok = kreg_clear();
    if (!ok) savesd_kreg_warn |= KWARN_ESCRITURA;
    if (!w || reg[4] != 1) return ok;
    if (str_same(rompath, reg + OWN_PATH)) return own_write(0, 0, 0, 0, 0, k ? kreg_crc() : 0, 0) && ok;
    /* Lo pendiente es de otro juego. Si registery.dat seguía como lo dejó
     * Warp Drive y lo acabamos de cambiar nosotros, se apunta el CRC nuevo:
     * si no, el arranque creería que arrancó el sistema de Krikzz. */
    if (k && (reg[6] & OWN_KC_OK) && rd32(reg + 8) == before && kreg_crc() != before) {
        wr32(reg + 8, kreg_crc());
        return own_flush() && ok;
    }
    return ok;
}

/* Fail closed before replacing the cartridge's save contents. */
int savesd_idle(void)
{
    int w=own_read(),k=kreg_load();
    if(!w && (f_stat(OWN_FILE,0)==FR_OK || f_stat(OWN_FILE ".bak",0)==FR_OK))return 0;
    return k>=0 && (!w || reg[4]!=1) && (!k || !kreg_pending()) && !savesd_kreg_warn;
}
