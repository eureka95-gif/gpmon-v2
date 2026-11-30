/* tcp_sender.h — v2 frame + TCP + ACK. Dekho tcp_sender.c top comment.
   Chahiye: queue.h + flash_spool.h + web.h (server config). Dusre project me copy karo: config source badlo. */
#ifndef GPMON_TCP_SENDER_H
#define GPMON_TCP_SENDER_H
#include <stdint.h>
#include "gpmon_queue.h"
/* v2 frame: 46-byte header + payload. See docs/PROTOCOL_V2.md */
#define GPMON_V2_HEADER 46u
#define GPMON_V2_ACK_SIZE 26u
void gpmon_tcp_task(void *arg);
int gpmon_seq_init(void);
int gpmon_seq_next(uint32_t *out);
int gpmon_seq_ready(void);
void gpmon_tcp_device_id(uint8_t out[4]); /* MAC last 4 */
size_t gpmon_make_v2_frame(const gpmon_record_t *r, const uint8_t dev[4], uint64_t epoch, uint8_t *frame);
int gpmon_check_v2_ack(const uint8_t *ack, const gpmon_record_t *r, const uint8_t dev[4], uint64_t *epoch_out, uint64_t last_epoch);
uint64_t gpmon_tcp_last_activity_us(void);
#endif
