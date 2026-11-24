/* queue.h — static ring queue for gpmon_record_t.
   Kya karta hai: capture task push karta hai, spill/TCP tasks claim karke nikalte hain.
   Chahiye: FreeRTOS critical section (sirf chhoti copy ke liye). Koi malloc/mutex nahi.
   Dusre project me copy karo: GPMON_QUEUE_CAP aur record type badlo, API waisi hi rahegi.
   Claim rule: claim_head copy karta hai + claimed=1 lagata hai. Slow kaam (flash/TCP)
   local copy par karo, phir finish_claim (tail badhao) ya cancel_claim (dobara try karo).
   Capture push kabhi claim ka wait nahi karta. */
#ifndef GPMON_QUEUE_H
#define GPMON_QUEUE_H
#include <stdbool.h>
#include "common.h"
#define GPMON_QUEUE_CAP 512u /* records, static. 512 * ~104B = ~53 KiB */
typedef struct {
  gpmon_record_t slots[GPMON_QUEUE_CAP];
  uint32_t head, tail, high_water;
  volatile uint8_t head_claimed;
} gpmon_queue_t;
void gpmon_queue_init(gpmon_queue_t *q);
bool gpmon_queue_push(gpmon_queue_t *q, const gpmon_record_t *r);
int gpmon_queue_claim_head(gpmon_queue_t *q, gpmon_record_t *out); /* 1 claimed, 0 empty/busy */
void gpmon_queue_finish_claim(gpmon_queue_t *q);
void gpmon_queue_cancel_claim(gpmon_queue_t *q);
uint32_t gpmon_queue_count(const gpmon_queue_t *q);
uint32_t gpmon_queue_high_water(const gpmon_queue_t *q);
#endif
