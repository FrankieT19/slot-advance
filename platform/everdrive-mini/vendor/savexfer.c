/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "savexfer.h"
#include "cart/cart.h"

#define BANK_BYTES 65536u

/* Fijar el tipo ANTES de cualquier acceso, en las dos direcciones.
 *
 * Esto es lo que faltaba en el lado de la lectura y vaciaba todos los
 * volcados. Al arrancar el menú, la configuración del cartucho se rehace sin
 * bits de tipo de guardado, así que al llegar aquí no emula ningún chip. */

/* EEPROM: dos chips con DIRECCIONAMIENTO distinto, no sólo tamaño distinto.
 * El de 4 Kbit (512 B) usa 6 bits de dirección; el de 64 Kbit (8 KB), 14.
 * Escribir con 14 una partida de 512 B manda un flujo de bits que el cartucho
 * no interpreta como el juego espera, y la partida no llega (visto con
 * Donkey Kong Country 3). El tamaño lo da la
 * propia partida: el OS guarda 512 u 8192 bytes según el chip. */
SAVEXFER_IWRAM
static u8 eep_bits_for(u32 len)
{
    return len <= 512 ? CART_EEP_512 : CART_EEP_8K;
}

/* Relee la EEPROM y la compara con lo que se quiso escribir. La EEPROM es
 * el único tipo que se escribe por protocolo serie, y ya falló una vez en
 * silencio: una comprobación de 8 en 8 bytes cuesta poco y convierte «no
 * llegó» en un reintento en vez de en una partida perdida. */
SAVEXFER_IWRAM
static int eep_matches(const u8 *src, u32 len)
{
    u8 got[8];
    for (u32 a = 0; a < len; a += 8) {
        cart_eeprom_read(got, a, 8);
        for (int k = 0; k < 8; k++)
            if (got[k] != src[a + k]) return 0;
    }
    return 1;
}

SAVEXFER_IWRAM
void savexfer_to_cart(u8 type, u8 *src, u32 len)
{
    cart_set_save(type);
    if (len == 0) return;

    if (type == CART_SAVE_EEPROM) {
        /* EEPROM no está en el espacio de memoria: protocolo serie propio. */
        cart_eeprom_bits(eep_bits_for(len));
        for (int tries = 0; tries < 2; tries++) {
            cart_eeprom_write(src, 0, len);
            if (eep_matches(src, len)) break;
        }
        return;
    }

    if (type == CART_SAVE_FLASH64 || type == CART_SAVE_FLASH128) {
        /* FLASH no se escribe por memoria. Borrado de chip, y luego cada byte
         * con su secuencia de comando (0xAA / 0x55 / 0xA0) dentro de
         * cart_flash_write. El de 128 K son dos bancos de 64 K. */
        u32 first = (len > BANK_BYTES) ? BANK_BYTES : len;
        cart_flash_erase();
        cart_flash_bank(0);
        cart_flash_write(src, 0, first);
        if (len > first) {
            cart_flash_bank(1);
            cart_flash_write(src + BANK_BYTES, 0, len - first);
        }
        cart_flash_bank(0);
        return;
    }

    cart_sram_write(src, 0, len);            /* SRAM y FRAM */
}

void savexfer_from_cart(u8 type, u8 *dst, u32 len)
{
    cart_set_save(type);
    if (len == 0) return;

    if (type == CART_SAVE_EEPROM) {
        cart_eeprom_bits(eep_bits_for(len));
        cart_eeprom_read(dst, 0, len);
        return;
    }

    if (type == CART_SAVE_FLASH64 || type == CART_SAVE_FLASH128) {
        /* El FLASH sí se LEE como memoria, pero el segundo banco hay que
         * conmutarlo con el comando 0xB0. El banco de SRAM (bits 7-8 de CONFIG)
         * es otro registro y aquí no sirve. */
        u32 first = (len > BANK_BYTES) ? BANK_BYTES : len;
        cart_flash_bank(0);
        cart_sram_read(dst, 0, first);
        if (len > first) {
            cart_flash_bank(1);
            cart_sram_read(dst + BANK_BYTES, 0, len - first);
        }
        cart_flash_bank(0);
        return;
    }

    cart_sram_read(dst, 0, len);
}

/* El FPGA guarda la EEPROM emulada en su SRAM, la de la pila, un bit por
 * byte (formato: savesd.c, eep_dump). Se lee en crudo con el tipo SRAM, del
 * banco 0, y se deja el cartucho sin tipo. */
void savexfer_eeprom_shadow(u8 *dst, u32 len)
{
    cart_set_save(CART_SAVE_SRAM);
    cart_sram_read(dst, 0, len);
    cart_set_save(CART_SAVE_NONE);
}
