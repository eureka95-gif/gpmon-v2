#ifndef GPMON_FLASH_SPOOL_H
#define GPMON_FLASH_SPOOL_H
/* SIMPLE spool: append-only circular log + head offset + checkpoint har 16 ACK par.
   NO compaction, NO rename recovery. pending==0 par file truncate to 0, head=0.
   Media size partition (bflb_mtd_info) se aati hai, hardcode NAHI.
   Full hone par oldest drop karne se pehle spool_oldest_dropped counter badhao +
   log karo — kabhi silently overwrite mat karo. */
#include <stdint.h>
#include "common.h"
#include "gpmon_queue.h"
int gpmon_spool_init(void);
int gpmon_spool_pending(uint32_t *n);
int gpmon_spool_push(const gpmon_record_t *r);
int gpmon_spool_peek(gpmon_record_t *r); /* 1 record, 0 empty, -1 error */
int gpmon_spool_ack(void);
int gpmon_spool_push_dead_letter(const gpmon_record_t *r);
int gpmon_spool_factory_reset(void);
int gpmon_spool_flush(void); /* checkpoint + close, reboot se pehle */
uint32_t gpmon_spool_write_failures(void);
uint32_t gpmon_spool_corrupt(void);
uint32_t gpmon_spool_used_bytes(void);
#endif
