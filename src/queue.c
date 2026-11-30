/* queue.c — dekho queue.h top comment. Static ring, claim-based, no malloc. */
#include "gpmon_queue.h"
#include "FreeRTOS.h"
#include "task.h"
#include <string.h>
void gpmon_queue_init(gpmon_queue_t *q) { if (q) memset(q, 0, sizeof(*q)); }
uint32_t gpmon_queue_count(const gpmon_queue_t *q) { return q ? q->head - q->tail : 0; }
uint32_t gpmon_queue_high_water(const gpmon_queue_t *q) { return q ? q->high_water : 0; }
bool gpmon_queue_push(gpmon_queue_t *q, const gpmon_record_t *r) {
  uint32_t used;
  if (!q || !r || r->length > GPMON_MAX_PACKET_BYTES) return false;
  taskENTER_CRITICAL();
  used = q->head - q->tail;
  if (used >= GPMON_QUEUE_CAP) { taskEXIT_CRITICAL(); return false; }
  q->slots[q->head % GPMON_QUEUE_CAP] = *r;
  q->head++;
  if (used + 1u > q->high_water) q->high_water = used + 1u;
  taskEXIT_CRITICAL();
  return true;
}
int gpmon_queue_claim_head(gpmon_queue_t *q, gpmon_record_t *out) {
  int claimed = 0;
  if (!q || !out) return 0;
  taskENTER_CRITICAL();
  if (q->tail != q->head && !q->head_claimed) {
    q->head_claimed = 1;
    *out = q->slots[q->tail % GPMON_QUEUE_CAP];
    claimed = 1;
  }
  taskEXIT_CRITICAL();
  return claimed;
}
void gpmon_queue_finish_claim(gpmon_queue_t *q) {
  if (!q) return;
  taskENTER_CRITICAL();
  if (q->head_claimed && q->tail != q->head) q->tail++;
  q->head_claimed = 0;
  taskEXIT_CRITICAL();
}
void gpmon_queue_cancel_claim(gpmon_queue_t *q) {
  if (!q) return;
  taskENTER_CRITICAL();
  q->head_claimed = 0;
  taskEXIT_CRITICAL();
}
