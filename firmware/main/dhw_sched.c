/*
 * dhw_sched.c - Orari del programma ACS della RoCon, vedi dhw_sched.h
 */

#include "dhw_sched.h"

#include <math.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "config.h"
#include "zigbee.h"

static const char *TAG = "dhw_sched";

#define SCHED_INDEX_HI    0x17   /* FA 17 DK: programma ACS (verificato 06/12/2026) */
#define SCHED_REPLY_ID    0x180  /* scheda che risponde alle richieste 31 .. */
#define SCHED_EMPTY       0x80   /* fascia vuota "--:--" */
#define SCHED_MAX_Q       96     /* 24:00 in quarti d'ora */
#define WRITE_GAP_MS      20     /* tra due frame scritti (il pannello ne manda 3 in ~10 ms) */

/* blocco 0 = feriali (lun-ven, giorni 1..5), blocco 1 = festivi (sab-dom, 6..7) */
static const uint8_t s_first_day[2] = { 1, 6 };
static const uint8_t s_last_day[2]  = { 5, 7 };

static const char *const s_names[DHW_SCHED_SLOTS] = {
    "dhw_sched_wd_1_start", "dhw_sched_wd_1_end",
    "dhw_sched_wd_2_start", "dhw_sched_wd_2_end",
    "dhw_sched_wd_3_start", "dhw_sched_wd_3_end",
    "dhw_sched_we_1_start", "dhw_sched_we_1_end",
    "dhw_sched_we_2_start", "dhw_sched_we_2_end",
    "dhw_sched_we_3_start", "dhw_sched_we_3_end",
};

/* Ultimi valori letti dal bus, in quarti d'ora (o SCHED_EMPTY); -1 = non ancora letto.
 * Scritti da rocon_task (risposte) e da rocon_write_task (comandi): spinlock. */
static int16_t s_q[2][3][2] = {
    { { -1, -1 }, { -1, -1 }, { -1, -1 } },
    { { -1, -1 }, { -1, -1 }, { -1, -1 } },
};
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;

const char *dhw_sched_name(int slot)
{
    return (slot >= 0 && slot < DHW_SCHED_SLOTS) ? s_names[slot] : NULL;
}

static int slot_of(const char *name)
{
    for (int i = 0; i < DHW_SCHED_SLOTS; i++) {
        if (strcmp(s_names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

bool dhw_sched_is_name(const char *name)
{
    return name != NULL && slot_of(name) >= 0;
}

void dhw_sched_build_read(int i, can_frame_t *f)
{
    int block = i / 3, cycle = i % 3;
    memset(f, 0, sizeof(*f));
    f->id = ROCON_REQUEST_CAN_ID;
    f->len = 7;
    f->data[0] = 0x31;
    f->data[2] = 0xFA;
    f->data[3] = SCHED_INDEX_HI;
    f->data[4] = (uint8_t)((s_first_day[block] << 4) | cycle);
}

/* Valore per HA in ore; fascia vuota = 0 */
static float q_to_hours(int16_t q)
{
    return (q < 0 || q == SCHED_EMPTY) ? 0.0f : q / 4.0f;
}

void dhw_sched_on_frame(const can_frame_t *f)
{
    /* risposta: 22 xx FA 17 DK <inizio> <fine> dalla scheda */
    if (f->id != SCHED_REPLY_ID || f->len < 7 || (f->data[0] & 0x0F) != 0x02 ||
        f->data[2] != 0xFA || f->data[3] != SCHED_INDEX_HI) {
        return;
    }
    int day = f->data[4] >> 4, cycle = f->data[4] & 0x0F;
    int block = day == s_first_day[0] ? 0 : day == s_first_day[1] ? 1 : -1;
    if (block < 0 || cycle > 2) {
        return;   /* gli altri giorni non sono esposti (si scrivono a blocchi) */
    }
    int16_t a = f->data[5], b = f->data[6];
    bool valid = (a == SCHED_EMPTY && b == SCHED_EMPTY) ||
                 (a <= SCHED_MAX_Q && b <= SCHED_MAX_Q);
    if (!valid) {
        ESP_LOGW(TAG, "risposta FA 17 %02X non valida: %02X %02X", f->data[4], a, b);
        return;
    }
    portENTER_CRITICAL(&s_lock);
    s_q[block][cycle][0] = a;
    s_q[block][cycle][1] = b;
    portEXIT_CRITICAL(&s_lock);

    int slot = block * 6 + cycle * 2;
    zigbee_notify_rocon_value(s_names[slot],     q_to_hours(a));
    zigbee_notify_rocon_value(s_names[slot + 1], q_to_hours(b));
}

void dhw_sched_write(const char *name, float hours)
{
    int slot = slot_of(name);
    if (slot < 0) {
        return;
    }
    int block = slot / 6, cycle = (slot % 6) / 2, which = slot % 2;
    int16_t q = (int16_t)lroundf(hours * 4.0f);
    if (q < 0 || q > SCHED_MAX_Q) {
        ESP_LOGW(TAG, "%s = %g fuori da 0..24 h, ignorato", name, (double)hours);
        return;
    }

    int16_t blk[3][2];
    portENTER_CRITICAL(&s_lock);
    memcpy(blk, s_q[block], sizeof(blk));
    portEXIT_CRITICAL(&s_lock);
    for (int k = 0; k < 3; k++) {
        if (blk[k][0] < 0 || blk[k][1] < 0) {
            ESP_LOGW(TAG, "%s: orari del blocco non ancora letti dal bus, ignorato", name);
            return;
        }
    }

    /* fascia vuota: per HA vale 0 -> 0, quindi parte da li' */
    int16_t start = blk[cycle][0] == SCHED_EMPTY ? 0 : blk[cycle][0];
    int16_t end   = blk[cycle][1] == SCHED_EMPTY ? 0 : blk[cycle][1];
    if (which == 0) start = q; else end = q;
    if (start == end) {
        blk[cycle][0] = blk[cycle][1] = SCHED_EMPTY;   /* inizio = fine: fascia vuota */
    } else if (start > end) {
        ESP_LOGW(TAG, "%s: inizio %d:%02d dopo la fine %d:%02d, ignorato (torna il valore della RoCon)",
                 name, start / 4, start % 4 * 15, end / 4, end % 4 * 15);
        return;
    } else {
        blk[cycle][0] = start;
        blk[cycle][1] = end;
    }

    /* come il pannello: le tre fasce di ogni giorno del blocco */
    int sent = 0, failed = 0;
    for (int day = s_first_day[block]; day <= s_last_day[block]; day++) {
        for (int k = 0; k < 3; k++) {
            can_frame_t f = { .id = ROCON_REQUEST_CAN_ID, .len = 7,
                              .data = { 0x30, 0x00, 0xFA, SCHED_INDEX_HI, (uint8_t)((day << 4) | k),
                                        (uint8_t)blk[k][0], (uint8_t)blk[k][1] } };
            if (can_bus_send(&f) == ESP_OK) sent++; else failed++;
            vTaskDelay(pdMS_TO_TICKS(WRITE_GAP_MS));
        }
    }
    if (failed == 0) {
        portENTER_CRITICAL(&s_lock);
        memcpy(s_q[block], blk, sizeof(blk));
        portEXIT_CRITICAL(&s_lock);
    }
    ESP_LOGI(TAG, "%s = %g h: orari %s scritti (%d frame, %d non inviati): "
             "%02X-%02X %02X-%02X %02X-%02X", name, (double)hours, block ? "festivi" : "feriali",
             sent, failed, blk[0][0], blk[0][1], blk[1][0], blk[1][1], blk[2][0], blk[2][1]);
}
