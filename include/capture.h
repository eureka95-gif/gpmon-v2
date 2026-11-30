/* capture.h — UART capture API. Dekho capture.c top comment.
   Chahiye: queue.h. Dusre project me copy karo: pin/baud badlo. */
#ifndef GPMON_CAPTURE_H
#define GPMON_CAPTURE_H
#include <stdbool.h>
#include "common.h"
#include "gpmon_queue.h"
typedef struct { uint32_t rx_bytes, ring_overflows, uart_error_events; } gpmon_capture_stats_t;
bool gpmon_capture_init(gpmon_queue_t *q);
void gpmon_capture_poll(void);
void gpmon_capture_stats(gpmon_capture_stats_t *out);
void gpmon_capture_heartbeat(void); /* called every poll, for watchdog */
uint64_t gpmon_capture_last_poll_us(void);
#endif
