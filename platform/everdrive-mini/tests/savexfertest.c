/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* CARTUCHO SIMULADO — la mitad del ciclo de guardado que SÍ se puede probar
 * sin la consola en la mano.
 *
 * Modela lo que el aparato hace de verdad, incluidas las tres cosas que nos
 * han costado tres vueltas de hardware:
 *
 *   1. El FPGA emula UN chip, el que diga cart_set_save(). Si no se ha
 *      fijado, la ventana de guardado no corresponde a nada y se lee 0xFF.
 *   2. Un FLASH no se programa escribiendo en memoria. Sin la secuencia de
 *      comando (0xAA / 0x55 / 0xA0) la escritura se pierde en silencio.
 *   3. El FLASH de 128 K son dos bancos de 64 K con conmutación propia.
 *
 * Lo que este simulador NO prueba: que el FPGA real se comporte como aquí se
 * modela, ni si la memoria del cartucho sobrevive al apagado. Eso sólo lo dice
 * la consola.
 */
#include <stdio.h>
#include <string.h>
#include "../vendor/cart/cart.h"
#include "../vendor/savexfer.h"

#define CHIP_MAX 131072u

static unsigned char chip[CHIP_MAX];
static unsigned char eeprom[8192];
static unsigned char cur_type;          /* 0 = el FPGA no emula nada */
static unsigned char chip_eep_bits = CART_EEP_8K;   /* el chip del juego */
static unsigned char lib_eep_bits  = CART_EEP_8K;   /* cart_eeprom_bits */
static int eep_drop_writes;                          /* escrituras que «no llegan» */
static unsigned char bank;
static int erased;

static int fails, checks;
static void ok(const char *what, int cond)
{
    checks++;
    if (!cond) { fails++; printf("  FALLO  %s\n", what); }
    else printf("  ok     %s\n", what);
}

static void cart_reset(void)      /* como cart_begin(): borra los bits de tipo */
{
    memset(chip, 0xFF, sizeof chip);
    memset(eeprom, 0xFF, sizeof eeprom);
    cur_type = 0; bank = 0; erased = 0;
}
/* Apagar y volver al menú: el contenido del chip se conserva (es justo la
 * premisa que el aparato tiene que cumplir), pero cart_begin() reconstruye
 * cart_cfg y borra los bits de tipo. */
static void cart_reset_type_only(void) { cur_type = 0; bank = 0; }

static int is_flash(void) { return cur_type == CART_SAVE_FLASH64 || cur_type == CART_SAVE_FLASH128; }
static int is_sram(void)  { return cur_type == CART_SAVE_SRAM; }

/* ---- la capa del cartucho (src/cart/cart.h), simulada ---- */
void cart_set_save(unsigned t)         { cur_type = (unsigned char)t; }
void cart_flash_bank(unsigned b)       { bank = b & 1; }
int  cart_flash_erase(void)            { if (is_flash()) { memset(chip, 0xFF, sizeof chip); erased = 1; } return 0; }

void cart_flash_write(const void *src, uint32_t addr, uint32_t len)
{
    if (!is_flash()) return;                 /* sin tipo fijado no pasa nada */
    const unsigned char *s = src;
    u32 base = (u32)bank * 65536u;
    while (len--) { if (base + addr < CHIP_MAX) chip[base + addr] = *s; addr++; s++; }
}

/* La ventana de memoria. Escribir aquí SOLO cuaja si el chip es SRAM: en un
 * FLASH una escritura plana no programa nada, que es el fallo que teníamos. */
void cart_sram_write(const void *src, uint32_t off, uint32_t len)
{
    if (!is_sram()) return;
    memcpy(chip + off, src, len);
}
void cart_sram_read(void *dst, uint32_t off, uint32_t len)
{
    if (cur_type == 0) { memset(dst, 0xFF, len); return; }   /* nada emulado */
    u32 base = is_flash() ? (u32)bank * 65536u : 0;
    memcpy(dst, chip + base + off, len);
}
/* Con el direccionamiento equivocado el flujo de bits no se interpreta como
 * el juego espera: se modela como que no llega nada. */
void cart_eeprom_bits(unsigned size) { lib_eep_bits = (unsigned char)size; }
int cart_eeprom_write(const void *src, uint32_t addr, uint32_t len)
{
    if (cur_type != CART_SAVE_EEPROM) return 1;
    if (lib_eep_bits != chip_eep_bits) return 1;
    if (eep_drop_writes > 0) { eep_drop_writes--; return 1; }
    memcpy(eeprom + addr, src, len); return 0;
}
void cart_eeprom_read(void *dst, uint32_t addr, uint32_t len)
{
    if (cur_type != CART_SAVE_EEPROM) { memset(dst, 0xFF, len); return; }
    if (lib_eep_bits != chip_eep_bits) { memset(dst, 0xFF, len); return; }
    memcpy(dst, eeprom + addr, len);
}

/* ---- utilidades de prueba ---- */
static void fill_pattern(unsigned char *p, u32 n, unsigned seed)
{
    /* El termino (i>>16) es imprescindible: sin el, el patron se repite cada
     * 64 KB y los dos bancos del FLASH 128 salen identicos por construccion,
     * lo que haria pasar la prueba del banco alto sin probar nada. */
    for (u32 i = 0; i < n; i++)
        p[i] = (unsigned char)(seed + i * 31 + (i >> 8) * 7 + (i >> 16) * 101);
}
static int all_ff(const unsigned char *p, u32 n)
{
    for (u32 i = 0; i < n; i++) if (p[i] != 0xFF) return 0;
    return 1;
}

/* Un ciclo completo: la partida entra, el juego la deja ahí, el menú la lee. */
static int round_trip(u8 type, u32 len)
{
    static unsigned char orig[CHIP_MAX], back[CHIP_MAX];
    cart_reset();
    fill_pattern(orig, len, (unsigned)type);

    savexfer_to_cart(type, orig, len);      /* al lanzar el juego   */
    cart_reset_type_only();                 /* apagar y volver al menú */
    savexfer_from_cart(type, back, len);    /* al arrancar el menú  */

    return memcmp(orig, back, len) == 0;
}

__declspec(dllexport) int run_tests(void)
{
    printf("Transporte de partidas — cartucho simulado\n\n");

    ok("SRAM 32K ida y vuelta",        round_trip(CART_SAVE_SRAM,    32768));
    ok("FLASH 64K ida y vuelta",       round_trip(CART_SAVE_FLASH64,  65536));
    ok("FLASH 128K ida y vuelta (2 bancos)", round_trip(CART_SAVE_FLASH128, 131072));
    ok("EEPROM 8K ida y vuelta",       round_trip(CART_SAVE_EEPROM,    8192));
    chip_eep_bits = CART_EEP_512;
    lib_eep_bits  = CART_EEP_8K;     /* lo que deja cart_begin() */
    ok("EEPROM 512 B ida y vuelta (6 bits de direccion, DKC3)", round_trip(CART_SAVE_EEPROM, 512));
    chip_eep_bits = CART_EEP_8K;
    eep_drop_writes = 1;             /* la primera pasada se pierde entera */
    ok("EEPROM 8K: si la primera escritura no llega, se relee y se reintenta",
       round_trip(CART_SAVE_EEPROM, 8192));
    eep_drop_writes = 0;

    /* REGRESIÓN 1: leer sin fijar el tipo devuelve vacío.
     * Es lo que pasaba en savesd_flush_pending, y por eso TODOS los volcados
     * salían en blanco. savexfer_from_cart debe fijarlo por su cuenta. */
    {
        static unsigned char src[65536], dst[65536];
        cart_reset();
        fill_pattern(src, 65536, 3);
        savexfer_to_cart(CART_SAVE_FLASH64, src, 65536);
        cur_type = 0;                        /* como deja cart_begin() */
        savexfer_from_cart(CART_SAVE_FLASH64, dst, 65536);
        ok("la lectura fija el tipo ella misma (no depende de quien llame)",
           memcmp(src, dst, 65536) == 0);

        /* Y la demostración de que el simulador muerde: sin fijarlo, vacío. */
        cur_type = 0;
        cart_sram_read(dst, 0, 65536);
        ok("sin tipo fijado, la ventana se lee toda 0xFF", all_ff(dst, 65536));
    }

    /* REGRESIÓN 2: una escritura plana no programa un FLASH. */
    {
        static unsigned char src[65536], dst[65536];
        cart_reset();
        fill_pattern(src, 65536, 9);
        cart_set_save(CART_SAVE_FLASH64);
        cart_sram_write(src, 0, 65536);        /* lo que hacia el codigo viejo */
        cart_sram_read(dst, 0, 65536);
        ok("escribir un FLASH como si fuera SRAM no graba nada", all_ff(dst, 65536));
    }

    /* REGRESIÓN 3: el FLASH se borra antes de programar, o quedan restos. */
    {
        static unsigned char a[65536], b[65536], back[65536];
        cart_reset();
        fill_pattern(a, 65536, 1);
        fill_pattern(b, 65536, 200);
        savexfer_to_cart(CART_SAVE_FLASH64, a, 65536);
        savexfer_to_cart(CART_SAVE_FLASH64, b, 65536);
        savexfer_from_cart(CART_SAVE_FLASH64, back, 65536);
        ok("una partida sustituye a la anterior sin mezclarse",
           memcmp(b, back, 65536) == 0);
        ok("y el borrado de chip se ejecuto", erased == 1);
    }

    /* El segundo banco del 128 existe de verdad y no es un espejo del primero. */
    {
        static unsigned char src[131072], back[131072];
        cart_reset();
        fill_pattern(src, 131072, 77);
        savexfer_to_cart(CART_SAVE_FLASH128, src, 131072);
        savexfer_from_cart(CART_SAVE_FLASH128, back, 131072);
        ok("el banco alto del FLASH 128 no es un espejo del bajo",
           memcmp(src + 65536, back + 65536, 65536) == 0 &&
           memcmp(back, back + 65536, 65536) != 0);
    }

    printf("\n  RESULTADO: %s (%d fallos de %d)\n",
           fails ? "FALLOS" : "OK", fails, checks);
    return fails ? 1 : 0;
}
