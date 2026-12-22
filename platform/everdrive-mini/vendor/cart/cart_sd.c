/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Capa propia del EverDrive GBA Mini: arrancar la microSD y escribir en ella
 * (cart.h). Sólo se usa con el menú en marcha, así que vive en ROM y deja la
 * IWRAM para lo que la fase 2 del cargador sí necesita (cart_io.c).
 *
 * Referencia: docs/HARDWARE-EVERDRIVE.md, §4.3 y §4.6. */
#include "cart.h"
#include "cart_hw.h"

/* ================= arranque (§4.3) ================= */

int sd_init(void)
{
    sd_high_cap = 0;
    sd_stream_mark(0xFFFFFFFFu);
    sdbus_speed(0);
    sdbus_clocks(SC_CLK8);
    for (unsigned k = 0; k < 40; k++) sdbus_dat_out(0xFF);
    sd_command(0, 0x1AA);
    for (unsigned k = 0; k < 40; k++) sdbus_dat_out(0xFF);

    int r = sd_command(8, 0x1AA);
    if (r != SD_OK && r != SD_E_TIMEOUT) return SD_E_INIT;
    const int v2 = (r == SD_OK);         /* responde a CMD8: especificación 2.0 o posterior */

    unsigned n;
    for (n = 0; n < 2048; n++) {
        if (sd_command(55, 0)) return SD_E_INIT;
        if (v2 && !(sd_resp[3] & 1)) continue;          /* aún no lista para datos */
        r = sd_command(41, 0x40300000u);                 /* alta capacidad, 3,2-3,4 V */
        if (!v2 && r) return SD_E_INIT;
        if (sd_resp[1] & 0x80) break;                    /* OCR: encendida */
    }
    if (n == 2048) return SD_E_INIT;
    sd_high_cap = (uint8_t)(v2 && (sd_resp[1] & 0x40));

    if (sd_command(2, 0)) return SD_E_INIT;             /* CID */
    if (sd_command(3, 0)) return SD_E_INIT;             /* RCA, en R6 */
    const uint32_t rca = (uint32_t)sd_resp[1] << 24 | (uint32_t)sd_resp[2] << 16
                       | (uint32_t)sd_resp[3] << 8 | sd_resp[4];
    sd_command(7, 0);                                    /* deseleccionar: no responde */
    if (sd_command(9, rca)) return SD_E_INIT;           /* CSD */
    if (sd_command(7, rca)) return SD_E_INIT;           /* seleccionar */
    if (sd_command(55, rca)) return SD_E_INIT;
    if (sd_command(6, 2)) return SD_E_INIT;             /* ACMD6: bus de 4 bits */
    sdbus_speed(1);
    return SD_OK;
}

/* ================= escritura (§4.6) ================= */

/* CRC16-CCITT (0x1021, inicio 0), MSB primero, con una tabla de 16 entradas
 * que se calcula la primera vez. */
static uint16_t nib[16];

static void nib_build(void)
{
    for (unsigned v = 0; v < 16; v++) {
        unsigned c = v << 12;
        for (unsigned k = 0; k < 4; k++) c = (c & 0x8000) ? ((c << 1) ^ 0x1021) : (c << 1);
        nib[v] = (uint16_t)c;
    }
}

static uint16_t crc16(const uint8_t *p, unsigned n)
{
    unsigned c = 0;
    while (n--) {
        unsigned b = *p++;
        c = (c << 4) ^ nib[((c >> 12) ^ (b >> 4)) & 15];
        c = (c << 4) ^ nib[((c >> 12) ^ b) & 15];
        c &= 0xFFFF;
    }
    return (uint16_t)c;
}

/* Los cuatro CRC16 salen en 16 ciclos: en cada uno, un bit de cada línea
 * (línea k en el bit k del nibble), del bit 15 al 0. Dos ciclos por byte,
 * nibble alto primero: 8 bytes. */
static void crc_interleave(const uint16_t c[4], uint8_t out[8])
{
    for (int bit = 15, k = 0; bit > 0; bit -= 2, k++) {
        unsigned hi = 0, lo = 0;
        for (unsigned l = 0; l < 4; l++) {
            hi |= ((c[l] >> bit) & 1u) << l;
            lo |= ((c[l] >> (bit - 1)) & 1u) << l;
        }
        out[k] = (uint8_t)(hi << 4 | lo);
    }
}

static uint16_t lanes_raw[256];          /* la RAM de CRC: 128 bytes por línea DAT */

static int write_block(const void *src)
{
    sdbus_clocks(SC_CLK2);
    sdbus_dat_out(0xFF);
    sdbus_dat_out(0xF0);                 /* inicio: las cuatro líneas a 0 */

    reg_put(R_SD_CRC, 0);
    sdbus_clocks(SC_CLK4);
    dma_run(DMA3_REGS, src, reg_addr(R_SD_DAT), 256, DMA_DST_FIXED);

    reg_put(R_SD_CRC, 0);
    dma_run(DMA3_REGS, reg_addr(R_SD_CRC), lanes_raw, 256, DMA_SRC_FIXED);
    const uint8_t *lane = (const uint8_t *)lanes_raw;
    uint16_t c[4];
    for (unsigned l = 0; l < 4; l++) c[l] = crc16(lane + l * 128, 128);

    uint8_t out[8];
    crc_interleave(c, out);
    sdbus_clocks(SC_CLK2);
    for (unsigned k = 0; k < 8; k++) sdbus_dat_out(out[k]);

    sdbus_clocks(SC_CLK1);
    sdbus_dat_out(0xFF);
    sdbus_dat_in();
    unsigned n = 1024;
    while ((sdbus_dat_in() & 1) && --n) { }
    if (!n) return SD_E_TIMEOUT;
    unsigned status = 0;
    for (unsigned k = 0; k < 3; k++) status = (status << 1) | (sdbus_dat_in() & 1);
    if (status != 2) return status == 5 ? SD_E_CRC : SD_E_WRITE;

    sdbus_clocks(SC_CLK1);
    sdbus_dat_in();
    return sd_wait_ready();              /* fin de ocupado: la tarjeta grabó el bloque */
}

/* TANDA (2026-10-08): con ella puesta, el flujo de escritura (CMD25) no se
 * cierra al acabar la llamada, y la siguiente escritura que empiece justo en
 * el sector que sigue lo continúa. FatFs escribe de cluster en cluster (8
 * sectores con clusters de 4 KB): sin esto, una partida de 128 KB eran 32
 * CMD25, cada una con su CMD12 y su espera a que la tarjeta grabe (2-4 s al
 * arrancar, medido en la consola). El flujo se cierra (sd_stop) al quitar la
 * tanda, al sincronizar FatFs (CTRL_SYNC), antes de cualquier lectura y ante
 * una escritura que no sea la siguiente. Sólo la pide el volcado al arrancar,
 * que relee y compara entera la copia antes de darla por buena. */
static uint8_t wbatch;
unsigned sd_wr_opens;                    /* CMD25 enviados (cronometraje del arranque) */
void sd_write_batch(int on) { wbatch = (uint8_t)(on != 0); }

/* Los bloques, desde *sector, hasta acabar o hasta el primer error; avanza
 * los punteros por lo ya grabado, para seguir desde ahí al reintentar. */
static int write_run(uint32_t *sector, const uint8_t **s, unsigned *count)
{
    if (!(wbatch && sd_wstream_next() == *sector)) {
        if (sd_stop()) return SD_E_STOP;
        if (sd_command(25, sd_high_cap ? *sector : *sector << 9)) return SD_E_WRITE;
        sd_wr_opens++;
        sd_stream_mark(*sector);         /* abierto: sd_stop mandará CMD12 */
    }
    for (; *count; (*count)--, *s += 512) {
        int e = write_block(*s);
        if (e) return e;
        sd_stream_mark(++*sector);       /* el siguiente del flujo */
    }
    return SD_OK;
}

/* RECUPERARSE (2026-10-09). Si un bloque falla (la tarjeta tarda más de lo
 * que se espera, o lo rechaza), la tarjeta se queda a medias: antes se
 * devolvía el error y todo lo que venía detrás fallaba también, hasta apagar.
 * En la consola, un volcado de Pokémon Esmeralda escribió y releyó bien su
 * copia y no pudo renombrarla, y ese arranque ni siquiera dejó su línea en
 * ARRANQUE.TXT. Ahora: esperar a que acabe de grabar, reiniciarla y seguir
 * desde el bloque que falló. Lo ya aceptado está grabado (se espera su fin de
 * ocupado), y el volcado relee entera su copia antes de darla por buena. */
#define SD_RETRIES 3
unsigned sd_retries, sd_reinits;

int sd_recover(void)
{
    sd_reinits++;
    sdbus_clocks(SC_CLK1);
    sd_wait_ready();                     /* que acabe lo que estuviera grabando */
    return sd_init();                    /* CMD0: vuelve a reposo, sin flujo abierto */
}

int sd_write(uint32_t sector, const void *src, unsigned count)
{
    if (!nib[1]) nib_build();
    const uint8_t *s = (const uint8_t *)src;
    int e = write_run(&sector, &s, &count);
    for (unsigned t = 0; e && t < SD_RETRIES; t++) {
        sd_retries++;
        sd_recover();
        e = write_run(&sector, &s, &count);
    }
    if (e) { sd_recover(); return e; }   /* que lo siguiente encuentre la tarjeta en reposo */
    if (wbatch) return SD_OK;
    return sd_stop_safe() ? SD_E_STOP : SD_OK;
}

int sd_stop_safe(void)
{
    if (!sd_stop()) return SD_OK;
    sd_retries++;
    return sd_recover() ? SD_E_STOP : SD_OK;   /* los bloques ya estaban grabados */
}

int sd_read_safe(uint32_t sector, void *dst, unsigned count)
{
    int e = sd_read(sector, dst, count);
    for (unsigned t = 0; e && t < SD_RETRIES; t++) {
        sd_retries++;
        sd_recover();
        e = sd_read(sector, dst, count);
    }
    return e;
}
