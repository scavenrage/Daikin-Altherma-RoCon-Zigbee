/*
 * dhw_sched.h - Orari del programma ACS della RoCon (fasce feriali e festive)
 *
 * Trovato con lo sniffing del bus il 06/12/2026 (non presente nei progetti di
 * riferimento): il pannello legge gli orari con 31 00 FA 17 DK 00 00 e li scrive
 * con 30 00 FA 17 DK <inizio> <fine>, dove D = giorno (1 = lunedi' ... 7 =
 * domenica), K = fascia (0..2), inizio e fine in quarti d'ora (14 1C = 05:00 ->
 * 07:00, 60 = 24:00) e 80 = fascia vuota ("--:--"). Risponde la scheda 0x180.
 *
 * Il bridge espone due blocchi, come li usa l'autore: feriali (lun-ven, letto dal
 * lunedi') e festivi (sab-dom, letto dal sabato). Una scrittura da HA riscrive le
 * tre fasce di tutti i giorni del blocco, come fa il pannello per un giorno.
 *
 * Valori verso HA in ore (5.25 = 05:15). Fascia vuota = inizio e fine a 0; per
 * svuotare una fascia da HA si mette inizio = fine.
 */

#pragma once

#include <stdbool.h>

#include "can_bus.h"

/* 12 valori: blocco (0 feriali, 1 festivi) x fascia (0..2) x inizio/fine */
#define DHW_SCHED_SLOTS      12
/* letture per giro: blocco x fascia */
#define DHW_SCHED_READS      6

/** Nome del valore (es. "dhw_sched_wd_1_start"), usato nella mappa di zigbee.c. */
const char *dhw_sched_name(int slot);

/** true se name e' uno dei valori degli orari. */
bool dhw_sched_is_name(const char *name);

/** Prepara la richiesta di lettura i (0..DHW_SCHED_READS-1). */
void dhw_sched_build_read(int i, can_frame_t *f);

/** Da chiamare per ogni frame ricevuto: tiene le risposte della scheda agli orari
 *  e passa i valori a zigbee_notify_rocon_value. */
void dhw_sched_on_frame(const can_frame_t *f);

/** Comando da HA (ore). Riscrive il blocco intero sul bus. Da chiamare dal task
 *  delle scritture CAN (attende qualche ms tra un frame e l'altro). */
void dhw_sched_write(const char *name, float hours);
