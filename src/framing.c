/* framing.c — 100 ms silence se UART bytes ko packet me band karta hai.
   Kya karta hai: feed/tick se packet close, truncated/UART-error flag, sequence lekar queue me push.
   Chahiye: queue.h + tcp_sender.h (sirf gpmon_seq_next ke liye).
   Dusre project me copy karo: GPMON_FRAME_GAP_US / MAX_PACKET_BYTES badlo, seq source badlo. */
#include "framing.h"
#include "tcp_sender.h"
#include "counters.h"
#include <string.h>
void gpmon_framer_init(gpmon_framer_t *f, uint8_t source_id) {
  if (!f) return;
  memset(f, 0, sizeof(*f));
  f->source_id = source_id;
}
static void close_packet(gpmon_framer_t *f, gpmon_queue_t *q) {
  gpmon_record_t rec;
  memset(&rec, 0, sizeof(rec));
  rec.first_byte_us = f->first_byte_us;
  rec.source_id = f->source_id;
  if (gpmon_seq_next(&rec.sequence) != 0) {
    f->stats.packets_dropped++;
    f->stats.bytes_dropped += f->total_length;
    if (f->dropped_before != 0xFFFFu) f->dropped_before++;
    f->open = false;
    return;
  }
  rec.length = f->length;
  rec.total_length = f->total_length > 0xFFFFu ? 0xFFFFu : (uint16_t)f->total_length;
  rec.dropped_before = f->dropped_before;
  rec.flags = f->flags | (f->dropped_before ? GPMON_FLAG_LOSS_BEFORE : 0u);
  memcpy(rec.payload, f->payload, f->length);
  f->stats.packets_completed++;
  if (f->flags & GPMON_FLAG_TRUNCATED) {
    f->stats.packets_truncated++;
    f->stats.bytes_truncated += f->total_length - f->length;
    g_counters.packets_truncated++;
  }
  if (gpmon_queue_push(q, &rec)) {
    f->stats.packets_queued++;
    f->dropped_before = 0;
  } else {
    f->stats.packets_dropped++;
    f->stats.bytes_dropped += f->total_length;
    g_counters.packets_dropped++;
    if (f->dropped_before != 0xFFFFu) f->dropped_before++;
  }
  f->open = false;
}
void gpmon_framer_feed(gpmon_framer_t *f, gpmon_queue_t *q, const uint8_t *data, uint32_t len, uint64_t now_us) {
  if (!f || !q || !data || len == 0) return;
  if (f->open && now_us >= f->last_byte_us && now_us - f->last_byte_us >= GPMON_FRAME_GAP_US)
    close_packet(f, q);
  if (!f->open) {
    f->open = true; f->length = 0; f->total_length = 0;
    f->first_byte_us = now_us; f->flags = f->pending_flags; f->pending_flags = 0;
  }
  for (uint32_t i = 0; i < len; i++) {
    if (f->length < GPMON_MAX_PACKET_BYTES) f->payload[f->length++] = data[i];
    else f->flags |= GPMON_FLAG_TRUNCATED;
    f->total_length++;
  }
  f->last_byte_us = now_us;
  f->stats.bytes_received += len;
}
void gpmon_framer_tick(gpmon_framer_t *f, gpmon_queue_t *q, uint64_t now_us) {
  if (!f || !q) return;
  if (f->open && now_us >= f->last_byte_us && now_us - f->last_byte_us >= GPMON_FRAME_GAP_US)
    close_packet(f, q);
}
void gpmon_framer_note_uart_error(gpmon_framer_t *f) {
  if (!f) return;
  f->stats.uart_error_events++;
  g_counters.uart_errors++;
  if (f->open) f->flags |= GPMON_FLAG_UART_ERROR;
  else f->pending_flags |= GPMON_FLAG_UART_ERROR;
}
