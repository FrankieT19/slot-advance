/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Partidas contra la microSD, con un ciclo propio (2026-10-07) que desde el
 * 2026-10-09 lleva al día también el registro del sistema de Krikzz, como
 * dato (krikzz_reg.h): cambiar de sistema en cualquier orden no pierde nada.
 *
 * La memoria de guardado del cartucho no llega a la SD sola. El ciclo:
 *
 *   al lanzar un juego : GBASYS/save/<rom>.<ext> -> cartucho
 *                        GBASYS/sys/registery.dat y
 *                        WARPDRIVE/SISTEMA/CARTUCHO.BIN = ese juego, pendiente
 *   al arrancar        : cartucho -> GBASYS/save/<rom>.<ext> del juego que
 *                        lanzó el último de los dos sistemas; nada pendiente
 *
 * Las partidas conservan los nombres de siempre (<rom>.srm/.eep/.fla en
 * GBASYS/save/, los emulados en GBASYS/emusave/): las que ya había se ven
 * igual. El tipo de guardado sale de la firma de la ROM (savetype.c).
 */
#ifndef SAVESD_H
#define SAVESD_H

#ifndef u8
#define u8  unsigned char
#endif
#ifndef u32
#define u32 unsigned int
#endif

#define SAVE_BUF_MAX 131072      /* FLASH-128, el mayor de los tipos */

/* Tipos de guardado. */
#define DB_NONE   0
#define DB_EEP    1
#define DB_SRM    2
#define DB_FLA64  3
#define DB_FLA128 4

/* Cómo guarda cada juego: lo dice la firma del SDK en su ROM (savetype.c),
 * que el cargador busca recorriéndola la primera vez; el resultado queda en
 * WARPDRIVE/SISTEMA/TIPOS.BIN. hdr = cabecera de la ROM (0xC0 bytes).
 * cached: 1 y db/rtc si ya se sabía. */
int  savesd_type_cached(const u8 *hdr, u32 rom_bytes, u8 *db, u8 *rtc);
int  savesd_type_store(const u8 *hdr, u32 rom_bytes, u8 db, u8 rtc);
u8   savesd_rank_to_db(u8 rank);           /* RANK_* (savetype.h) -> DB_*; sin firma, SRAM */

/* Ajustes por juego (Opciones del juego), WARPDRIVE/JUEGOS/<rom>.cfg. save:
 * 0 el de la firma, 1..4 DB_*; rtc: 1 encendido. savesd_romcfg los aplica
 * sobre lo detectado. */
int  savesd_cfg_get(const char *rompath, u8 *save, u8 *rtc);
int  savesd_cfg_set(const char *rompath, u8 save, u8 rtc);
void savesd_romcfg(const char *rompath, u8 *db, u8 *rtc);

/* DB_* -> CART_SAVE_* del cartucho (0 si el juego no guarda). */
u8   savesd_bi_type(u8 db);

/* Bytes que ocupa cada tipo de guardado (DB_*). */
u32  savesd_size_of(u8 db);

/* Antes de lanzar `rompath` (ruta absoluta, «/Juego.gba»): carga su partida
 * de GBASYS/save/ al buffer, relleno a 0xFF. Devuelve cuántos bytes hay que
 * devolver al cartucho. */
u32  savesd_prepare(const char *rompath, u8 db);
/* Igual, con `emu` = 1 para un juego emulado (partida en GBASYS/emusave/). */
u32  savesd_prepare_ex(const char *rompath, u8 db, int emu);

/* Apunta en WARPDRIVE/SISTEMA/CARTUCHO.BIN (y en el registery.dat de Krikzz)
 * que el juego lanzado es `rompath`, para que el próximo arranque, de
 * cualquiera de los dos sistemas, vuelque la partida a SU fichero. `hdr` es la
 * cabecera de la ROM (0xC0 bytes); `rtc`, si el juego lleva reloj. Devuelve
 * 1 si quedó escrito. */
int  savesd_register(const char *rompath, const u8 *hdr, u32 rom_bytes, u8 db, u8 rtc);
/* Con `emu` = 1 marca el juego como emulado (partida en GBASYS/emusave/). */
int  savesd_register_ex(const char *rompath, const u8 *hdr, u32 rom_bytes, u8 db, u8 rtc, int emu);

/* E8 — VOLCADO AL ARRANCAR. Lee CARTUCHO.BIN y registery.dat, decide cuál
 * lanzó el último juego y vuelca la memoria del cartucho a SU fichero de
 * GBASYS/save/, con las guardas descritas en savesd.c. Devuelve un DUMP_*; el detalle queda en savesd_last_dump. */
#define DUMP_NADA          0   /* el juego del registro no guarda */
#define DUMP_OK            1   /* partida escrita en la tarjeta */
#define DUMP_IGUAL         2   /* la tarjeta ya tenía exactamente eso */
#define DUMP_VACIO         3   /* el cartucho estaba en blanco: no se toca nada */
#define DUMP_SIN_REGISTRO  4   /* no hay CARTUCHO.BIN válido */
#define DUMP_ESCRITURA     5   /* falló escribir o verificar el temporal */
#define DUMP_RENOMBRE      6   /* falló sustituir el fichero bueno */
#define DUMP_DUDOSO        7   /* la copia de la EEPROM no tiene su forma: no se toca nada */
#define DUMP_AMBIGUO       8   /* registery.dat pendiente tras un CARTUCHO.BIN de 1.0: no se
                                * sabe de quién es el cartucho; no se copia y se avisa una vez */

typedef struct {
    int  result;
    u8   db;          /* tipo DB_* del juego */
    u32  len;         /* bytes volcados */
    u32  nonff;       /* bytes distintos de 0xFF */
    char name[40];    /* fichero del juego, para la pantalla de sistema */
} savesd_dump_t;

extern savesd_dump_t savesd_last_dump;
int  savesd_dump_pending(void);

/* 1 si no se pudo escribir GBASYS/sys/registery.dat (al lanzar, al volcar o
 * al olvidar): el arranque y el cargador avisan de que no se cambie de
 * sistema, porque el de Krikzz seguiría el registro viejo. */
extern int savesd_kreg_warn;
#define KWARN_ESCRITURA 1    /* registery.dat no se pudo escribir */
#define KWARN_AMBIGUO   2    /* DUMP_AMBIGUO: el aviso dice qué partida no se copió */
const char *savesd_kreg_text(int line);   /* el aviso del arranque: 0, 1 y 2; 5, el del cargador (LOAD_ERR_PENDING) */
void savesd_kreg_warn_launch(void);       /* el del cargador, al pie (si hace falta) */
void savesd_launch_failed(const char *rompath);   /* el cargador volvió sin lanzar */

/* Antes de lanzar `rompath`: si el volcado del arranque falló, se reintenta.
 * 0: normal (restaurar su partida de la SD). 1: lo pendiente es de este mismo
 * juego y sigue sin poder guardarse: lanzar SIN restaurar (el cartucho tiene
 * lo más nuevo). -1: es de otro juego y sigue sin poder guardarse: no lanzar
 * (LOAD_ERR_PENDING). */
int  savesd_before_launch(const char *rompath);

/* Tras restaurar o borrar la partida de `rompath`: si un registro (el propio
 * o el de Krikzz) apunta a ese juego con algo pendiente, deja de estarlo, para
 * que el próximo arranque de ninguno de los dos vuelque el cartucho encima. Devuelve 1 si el registro quedó coherente. */
int  savesd_forget_cart(const char *rompath);

/* Buffer compartido; lo llena savesd_prepare y lo consume el cargador. */
extern int savesd_read_error;
int savesd_idle(void);
extern u8 savesd_buf[SAVE_BUF_MAX];

#endif
