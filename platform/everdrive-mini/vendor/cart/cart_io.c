/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Capa propia del EverDrive GBA Mini: la parte que vive en IWRAM (cart.h).
 *
 * Todo lo de aquí lo puede necesitar la fase 2 del cargador, que corre
 * mientras el juego sobrescribe la PSRAM: configuración del cartucho, chips de
 * guardado (la partida vuelve al cartucho justo antes de arrancar), la copia a
 * la PSRAM y la lectura de la SD. gba.ld coloca este fichero entero en IWRAM y
 * tools/check-iwram.sh comprueba que no apunta a la PSRAM.
 *
 * Referencia: docs/HARDWARE-EVERDRIVE.md (los § de los comentarios). */
#include "cart.h"
#include "cart_hw.h"

static uint16_t cfg;                    /* copia de CONFIG: no se puede leer */
static uint8_t  sdcfg;                  /* copia de SD_CFG */
static uint8_t  eep_bits = CART_EEP_8K;
uint8_t  sd_resp[17];
uint8_t  sd_high_cap;

#define NO_STREAM 0xFFFFFFFFu
static uint32_t stream_next = NO_STREAM;   /* siguiente sector del flujo abierto */
static uint8_t  stream_w;                  /* el flujo abierto es de escritura (CMD25) */

/* Tope común de las esperas del controlador: ~1 s. */
#define IDLE_SPINS 0x100000u

/* CART_SIM (tools/sdsimtest.c): en el anfitrión sólo se compila la lectura y
 * los flujos (abajo); el resto lo pone una microSD simulada. */
#ifndef CART_SIM
static void cfg_put(void) { reg_put(R_CONFIG, cfg); }

void dma_run(uint32_t regs, const volatile void *src, volatile void *dst, unsigned halfwords, unsigned ctl)
{
    volatile uint32_t *r = (volatile uint32_t *)regs;
    r[0] = (uint32_t)src;
    r[1] = (uint32_t)dst;
    r[2] = (halfwords & 0xFFFFu) | ((uint32_t)(ctl | DMA_GO) << 16);
    for (unsigned n = 0; n < IDLE_SPINS && (r[2] & ((uint32_t)DMA_GO << 16)); n++) { }
}

/* ================= cartucho (§1, §2) ================= */

int cart_begin(void)
{
    reg_put(R_KEY, KEY_UNLOCK);
    cfg = CF_REGS | CF_PSRAM | CF_PSRAM_WE;
    cfg_put();
    sdcfg = 0;
    reg_put(R_SD_CFG, sdcfg);
    eep_bits = CART_EEP_8K;
    stream_next = NO_STREAM; stream_w = 0;
    return 0;
}

void cart_set_save(unsigned kind)
{
    cfg &= (uint16_t)~CF_SAVE_MASK;
    if (kind) cfg_put();                 /* de un chip a otro, pasando por ninguno */
    cfg |= (uint16_t)(kind & CF_SAVE_MASK);
    cfg_put();
}

void cart_set_rtc(int on)          { cfg = on ? (cfg | CF_RTC) : (cfg & (uint16_t)~CF_RTC); cfg_put(); }
void cart_set_big_rom(int big)     { cfg = big ? (cfg | CF_BIG_ROM) : (cfg & (uint16_t)~CF_BIG_ROM); cfg_put(); }
void cart_set_rom_bank(int high)   { cfg = high ? (cfg | CF_ROM_HI) : (cfg & (uint16_t)~CF_ROM_HI); cfg_put(); }
void cart_seal(void)               { cfg &= (uint16_t)~(CF_REGS | CF_PSRAM_WE); cfg_put(); }   /* CF_PSRAM se queda */

void cart_copy_to_rom(const void *src, void *dst, uint32_t bytes)
{
    dma_run(DMA3_REGS, src, dst, bytes >> 1, 0);
}

/* ================= memoria de guardado (§3) ================= */

static void save_bank(unsigned bank)
{
    cfg = (uint16_t)((cfg & ~CF_BANK_MASK) | ((bank << CF_BANK_SHIFT) & CF_BANK_MASK));
    cfg_put();
}

void cart_sram_read(void *dst, uint32_t off, uint32_t len)
{
    const volatile uint8_t *p = (const volatile uint8_t *)(SAVE_WINDOW + (off & 0xFFFFu));
    uint8_t *d = (uint8_t *)dst;
    save_bank(off >> 16);
    while (len--) *d++ = *p++;           /* bytes: la ventana no admite más */
    save_bank(0);
}

void cart_sram_write(const void *src, uint32_t off, uint32_t len)
{
    volatile uint8_t *p = (volatile uint8_t *)(SAVE_WINDOW + (off & 0xFFFFu));
    const uint8_t *s = (const uint8_t *)src;
    save_bank(off >> 16);
    while (len--) *p++ = *s++;
    save_bank(0);
}

static void flash_order(unsigned order)
{
    volatile uint8_t *f = (volatile uint8_t *)SAVE_WINDOW;
    f[0x5555] = 0xAA;
    f[0x2AAA] = 0x55;
    f[0x5555] = (uint8_t)order;
}

void cart_flash_bank(unsigned bank)
{
    flash_order(0xB0);
    *(volatile uint8_t *)SAVE_WINDOW = (uint8_t)(bank & 1);
}

int cart_flash_erase(void)
{
    flash_order(0x80);
    flash_order(0x10);
    for (uint32_t n = 0; n < 0x400000u; n++)
        if (*(volatile uint8_t *)SAVE_WINDOW == 0xFF) return 0;
    return 1;
}

void cart_flash_write(const void *src, uint32_t off, uint32_t len)
{
    volatile uint8_t *f = (volatile uint8_t *)SAVE_WINDOW;
    const uint8_t *s = (const uint8_t *)src;
    for (uint32_t i = 0; i < len; i++) {
        flash_order(0xA0);
        f[(off + i) & 0xFFFFu] = s[i];
    }
}

/* EEPROM (§3.3): un bit por media palabra, en el bit 0. */
void cart_eeprom_bits(unsigned bits) { eep_bits = (uint8_t)bits; }

/* Por dónde se habla con la EEPROM. EEP_WINDOW es la de siempre; el
 * diagnóstico del 2026-10-08 prueba también la de los juegos (0x0DFFFF00). */
static uint32_t eep_win = EEP_WINDOW;
void cart_eeprom_window(uint32_t addr) { eep_win = addr ? addr : EEP_WINDOW; }

/* LA SD, CALLADA ANTES DE TOCAR LA EEPROM (2026-10-08). Con un flujo de
 * lectura de la SD abierto y su controlador esperando el token de datos, la
 * EEPROM no responde: lo que se lee por su ventana no es la partida (salía
 * casi igual con DK1 que con DKC2, y otra vez bien en cuanto una escritura en
 * la SD cerraba el flujo). DKC2 guardaba y la veía al reiniciar; Warp Drive,
 * al arrancar, volcaba esa basura y al lanzar la escribía encima. Así que,
 * antes de cada acceso: cerrar el flujo y quitar la espera del token. */
static void eep_quiet(void)
{
    sd_stop();
    sdbus_clocks(SC_CLK1);              /* sin SC_TOKEN ni SC_TOKEN_NEW */
}

static unsigned eep_header(uint16_t *s, unsigned reading, unsigned block)
{
    unsigned n = 0;
    s[n++] = 1;
    s[n++] = reading ? 1 : 0;
    for (int b = (int)eep_bits - 1; b >= 0; b--) s[n++] = (uint16_t)((block >> b) & 1);
    return n;
}

void cart_eeprom_read(void *dst, uint32_t off, uint32_t len)
{
    uint16_t s[2 + 14 + 1], in[68];
    uint8_t *d = (uint8_t *)dst;
    eep_quiet();
    for (unsigned block = off >> 3, left = len >> 3; left; left--, block++) {
        unsigned n = eep_header(s, 1, block);
        s[n++] = 0;
        dma_run(DMA3_REGS, s, (volatile void *)eep_win, n, 0);
        dma_run(DMA3_REGS, (const volatile void *)eep_win, in, 68, 0);
        for (unsigned byte = 0; byte < 8; byte++) {   /* 4 bits de relleno, luego 64 de datos */
            unsigned v = 0;
            for (unsigned bit = 0; bit < 8; bit++) v = (v << 1) | (in[4 + byte * 8 + bit] & 1);
            *d++ = (uint8_t)v;
        }
    }
}

int cart_eeprom_write(const void *src, uint32_t off, uint32_t len)
{
    uint16_t s[2 + 14 + 64 + 1];
    const uint8_t *p = (const uint8_t *)src;
    int failed = 0;
    eep_quiet();
    for (unsigned block = off >> 3, left = len >> 3; left; left--, block++) {
        unsigned n = eep_header(s, 0, block);
        for (unsigned byte = 0; byte < 8; byte++, p++)
            for (int bit = 7; bit >= 0; bit--) s[n++] = (uint16_t)((*p >> bit) & 1);
        s[n++] = 0;
        dma_run(DMA3_REGS, s, (volatile void *)eep_win, n, 0);
        unsigned w = 0;                  /* listo cuando el bit 0 vuelve a 1 */
        while (w < 20000u && !(*(volatile uint16_t *)eep_win & 1)) w++;
        if (w == 20000u) failed++;
    }
    return failed;
}

/* ================= bus de la SD (§4.1, §4.2) ================= */

void sdbus_clocks(unsigned per_access)
{
    sdcfg = (uint8_t)((sdcfg & ~(SC_CLK_MASK | SC_TOKEN | SC_TOKEN_NEW)) | per_access);
    reg_put(R_SD_CFG, sdcfg);
}

void sdbus_speed(int fast)
{
    sdcfg = (uint8_t)(fast ? (sdcfg | SC_FAST) : (sdcfg & ~SC_FAST));
    reg_put(R_SD_CFG, sdcfg);
}

unsigned sdbus_idle(void)
{
    unsigned st = ST_BUSY;
    for (uint32_t n = 0; n < IDLE_SPINS; n++) {
        st = reg_get(R_STATUS);
        if (!(st & ST_BUSY)) break;
    }
    return st;
}

static void cmd_out(unsigned b)        { reg_put(R_SD_CMD, b & 0xFF); sdbus_idle(); }
static unsigned cmd_in(void)           { unsigned v = reg_get(R_SD_CMD) & 0xFF; sdbus_idle(); return v; }
static unsigned cmd_peek(void)         { return reg_get(R_SD_CFG) & 0xFF; }
void sdbus_dat_out(unsigned b)         { reg_put(R_SD_DAT, 0xFF00u | (b & 0xFF)); sdbus_idle(); }
unsigned sdbus_dat_in(void)            { unsigned v = reg_get(R_SD_DAT) >> 8; sdbus_idle(); return v & 0xFF; }

/* CRC7 de la línea CMD (polinomio x^7 + x^3 + 1), ya desplazado: bits 7..1. */
static unsigned crc7(const uint8_t *p, unsigned n)
{
    unsigned c = 0;
    while (n--) {
        unsigned b = *p++;
        for (unsigned k = 0; k < 8; k++, b <<= 1) {
            unsigned top = ((b >> 7) ^ (c >> 6)) & 1;
            c = (c << 1) & 0x7F;
            if (top) c ^= 0x09;
        }
    }
    return c << 1;
}

int sd_command(unsigned index, uint32_t arg)
{
    uint8_t f[6];
    f[0] = (uint8_t)(0x40 | index);
    f[1] = (uint8_t)(arg >> 24); f[2] = (uint8_t)(arg >> 16);
    f[3] = (uint8_t)(arg >> 8);  f[4] = (uint8_t)arg;
    f[5] = (uint8_t)(crc7(f, 5) | 1);

    sdbus_clocks(SC_CLK8);
    cmd_out(0xFF);
    for (unsigned k = 0; k < 6; k++) cmd_out(f[k]);
    if (index == 18) return SD_OK;       /* lectura múltiple: los datos llegan por DAT */

    const unsigned long_resp = (index == 2 || index == 9);
    const unsigned no_crc    = (index == 41 || index == 58);
    const unsigned len       = long_resp ? 17 : 6;

    cmd_in();
    sdbus_clocks(SC_CLK1);               /* un ciclo cada vez hasta ver el inicio */
    for (unsigned n = 0; cmd_peek() & 0xC0; n++) {
        if (n == 2048) return SD_E_TIMEOUT;
        cmd_in();
    }
    sdbus_clocks(SC_CLK8);
    for (unsigned k = 0; k + 1 < len; k++) sd_resp[k] = (uint8_t)cmd_in();
    sd_resp[len - 1] = (uint8_t)cmd_peek();

    if (!no_crc) {
        unsigned c = long_resp ? crc7(sd_resp + 1, 15) : crc7(sd_resp, 5);
        if ((c | 1) != sd_resp[len - 1]) return SD_E_CRC;
    }
    return SD_OK;
}

#endif /* CART_SIM */

/* ================= lectura (§4.4, §4.5) ================= */

/* Flujo de ESCRITURA abierto (cart_sd.c), y su siguiente sector. Lo cierra
 * sd_stop, igual que el de lectura; una lectura nunca lo continúa. */
void sd_stream_mark(uint32_t next) { stream_next = next; stream_w = next != NO_STREAM; }
uint32_t sd_wstream_next(void) { return stream_w ? stream_next : NO_STREAM; }

/* Fin de «ocupado»: la tarjeta tiene DAT0 bajo mientras graba. Se mide en
 * tiempo (cart_hw.h): antes eran 65 535 vueltas, que en la consola se quedaban
 * cortas alguna vez; la escritura daba error con la tarjeta aún grabando, y
 * todo lo que venía detrás fallaba también (Pokémon Esmeralda, 2026-10-09). */
uint32_t sd_busy_max;

int sd_wait_ready(void)
{
    const uint32_t t0 = sd_ticks();
    for (uint32_t n = 0; n < SD_BUSY_SPINS; n++) {
        if (sdbus_dat_in() == 0xFF) {
            const uint32_t dt = sd_ticks() - t0;
            if (dt > sd_busy_max) sd_busy_max = dt;
            return SD_OK;
        }
        if (sd_ticks() - t0 > SD_BUSY_TICKS) break;
    }
    sd_busy_max = sd_ticks() - t0;
    return SD_E_TIMEOUT;
}

int sd_stop(void)
{
    if (stream_next == NO_STREAM) return SD_OK;
    stream_next = NO_STREAM; stream_w = 0;
    if (sd_command(12, 0)) return SD_E_STOP;
    sdbus_clocks(SC_CLK1);
    sdbus_dat_in(); sdbus_dat_in(); sdbus_dat_in();
    sdbus_clocks(SC_CLK2);
    return sd_wait_ready() ? SD_E_STOP : SD_OK;
}

static int data_token(void)
{
    unsigned mode = SC_CLK4 | SC_TOKEN | SC_TOKEN_NEW;
    for (unsigned n = 0; n < 65000u; n++) {
        sdcfg = (uint8_t)((sdcfg & SC_FAST) | mode);
        reg_put(R_SD_CFG, sdcfg);
        (void)reg_get(R_SD_DAT);
        unsigned st = sdbus_idle();
        if (st & ST_BUSY) return -1;
        if (!(st & ST_EXPIRED)) return 0;
        mode = SC_CLK4 | SC_TOKEN;
    }
    return -1;
}

static uint16_t bounce[256];            /* para destinos impares: el DMA va de 2 en 2 */

int sd_read(uint32_t sector, void *dst, unsigned count)
{
    if (sector != stream_next || stream_w) {   /* uno de escritura se cierra antes */
        if (sd_stop()) return SD_E_STOP;
        if (sd_command(18, sd_high_cap ? sector : sector << 9)) return SD_E_READ;
        stream_next = sector;
    }
    uint8_t *d = (uint8_t *)dst;
    while (count--) {
        if (data_token()) { stream_next = NO_STREAM - 1; return SD_E_READ; }   /* reabrir la próxima vez */
        if ((uintptr_t)d & 1) {
            dma_run(DMA3_REGS, reg_addr(R_SD_DAT), bounce, 256, 0);
            const uint8_t *b = (const uint8_t *)bounce;
            for (unsigned i = 0; i < 512; i++) d[i] = b[i];
        } else
            dma_run(DMA3_REGS, reg_addr(R_SD_DAT), d, 256, 0);
        d += 512;
        stream_next++;
    }
    return SD_OK;
}
