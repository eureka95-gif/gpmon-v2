/* framing.h — 100ms silence framer API. Dekho framing.c top comment. Chahiye: queue.h. */
#ifndef GPMON_FRAMING_H
#define GPMON_FRAMING_H
#include "common.h"
#include "gpmon_queue.h"
typedef struct {
  uint32_t bytes_received, packets_completed, packets_queued, packets_dropped;
  uint32_t bytes_dropped, packets_truncated, bytes_truncated, uart_error_events;
} gpmon_framer_stats_t;
typedef struct {
  uint8_t payload[GPMON_MAX_PACKET_BYTES];
  uint16_t length;
  uint32_t total_length;
  uint64_t first_byte_us, last_byte_us;
  uint8_t flags, pending_flags, source_id;
  bool open;
  uint16_t dropped_before;
  gpmon_framer_stats_t stats;
} gpmon_framer_t;
void gpmon_framer_init(gpmon_framer_t *f, uint8_t source_id);
void gpmon_framer_feed(gpmon_framer_t *f, gpmon_queue_t *q, const uint8_t *data, uint32_t len, uint64_t now_us);
void gpmon_framer_tick(gpmon_framer_t *f, gpmon_queue_t *q, uint64_t now_us);
void gpmon_framer_note_uart_error(gpmon_framer_t *f);
#endif
