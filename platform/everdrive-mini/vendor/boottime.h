/* SPDX-FileCopyrightText: 2026 Sergio Ayala
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Cronometraje del arranque, medido en la consola.
 *
 * Cada fase del arranque deja una marca: el instante (TM0+TM1 en cascada, a
 * 16 384 por segundo) y cuántos sectores se han leído y escrito de la SD hasta
 * entonces. Al verse la interfaz, bt_save() añade una línea por arranque a
 * WARPDRIVE/ARRANQUE.TXT: milisegundos, sectores y llamadas de cada fase.
 *
 * El emulador no sirve para esto: no emula la SD del EverDrive, y el coste de
 * cada lectura es justo lo que se quiere medir. Fuera del hardware todo es
 * vacío. TM2/TM3 no se tocan: los usan la intro y «Revisar la SD». */
#ifndef BOOTTIME_H
#define BOOTTIME_H

/* En orden cronológico: la duración de una fase es la distancia a la marca
 * anterior que se haya puesto (algunas no se ponen en todos los arranques). */
enum {
    BT_MAIN,        /* entrada en main() */
    BT_MOUNT,       /* montar la SD */
    BT_COMPLETE,    /* leer de la SD la cola de la imagen */
    BT_IMG,         /* comprobar la imagen entera (CRC32), una vez */
    BT_SPLASH,      /* pintar la bienvenida */
    BT_LIB,         /* la biblioteca */
    BT_ROMS,        /* buscar ROMs nuevas en la raíz */
    BT_FAVS,        /* favoritos */
    BT_PART,        /* qué juegos tienen partida (pt_scan) */
    BT_PARTREF,     /* medición: la pasada de antes, para comparar (BT_AB) */
    BT_EMU,         /* juegos de las consolas emuladas */
    BT_REG,         /* leer registery.dat */
    BT_DUMP,        /* volcar a la SD la partida del último juego */
    BT_RECENT,      /* recientes */
    BT_PRE,         /* hasta justo antes de la intro */
    BT_I_FIRST,     /* primer fotograma de la intro en pantalla */
    BT_I_PRESS,     /* primer fotograma con PRESS START */
    BT_I_START,     /* START: empieza la salida por el portal */
    BT_I_END,       /* fin de la intro */
    BT_UI,          /* primera pantalla de la interfaz */
    BT_N
};

#define BT_F_SKIP    1u /* se saltó la intro antes de PRESS START */
#define BT_F_PT_SAME 2u /* medición: pt_scan nueva y vieja coinciden */
#define BT_F_PT_DIFF 4u /* medición: NO coinciden */

/* Además del arranque, los primeros redibujos de la interfaz que leen la SD
 * (mover el cursor en Inicio relee la paleta y las carátulas de la página):
 * bt_draw_begin antes de dibujar, bt_draw_end(pantalla) tras presentarla. Al
 * juntar BT_DRAWS se añade una línea «redibujos» al mismo fichero. */
#define BT_DRAWS 8

/* Los pasos del volcado (savesd.c), para saber en qué se va su tiempo: cada
 * marca cierra el paso que acaba en ella, desde la anterior puesta. Y las
 * escrituras de la SD mientras tanto: llamadas a disk_write, flujos CMD25
 * abiertos, la más lenta y el tiempo dentro de todas ellas. */
enum { BTD_START, BTD_CART, BTD_CMP, BTD_WRITE, BTD_VERIFY, BTD_RENAME, BTD_REG, BTD_N };

#ifdef BACKEND_ED
extern unsigned bt_rd_secs, bt_rd_calls, bt_wr_secs;
extern unsigned bt_wr_calls, bt_wr_ticks, bt_wr_max, bt_stop_ticks;
void bt_dump_step(int k);
void bt_start(void);
void bt_mark(int m);
void bt_flag(unsigned f);
void bt_save(void);
unsigned bt_now(void);
void bt_draw_begin(void);
void bt_draw_end(int screen);
#else
#define bt_start()  ((void)0)
#define bt_mark(m)  ((void)(m))
#define bt_flag(f)  ((void)(f))
#define bt_save()   ((void)0)
#define bt_dump_step(k)  ((void)(k))
#define bt_draw_begin()  ((void)0)
#define bt_draw_end(s)   ((void)(s))
#endif

#endif
