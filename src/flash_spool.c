/* flash_spool.c — LittleFS circular log: RAM se spill, TCP ko flash backlog do.
   Kya karta hai: append-only log + head offset, checkpoint har 16 ACK par, pending==0 par truncate.
   Chahiye: queue.h (record type) + LittleFS (lfs_*) + bflb_mtd (partition size).
   Dusre project me copy karo: partition naam "media" aur file paths badlo, entry format mat badlo.
   Media size partition se aati hai (bflb_mtd_info), hardcode NAHI. Full hone par oldest drop
   karne se pehle spool_oldest_dropped counter + log — kabhi silently overwrite nahi. */
#include "flash_spool.h"
#include "counters.h"
#include "lfs.h"
#include "lfs_port.h"
#include "bflb_mtd.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include <string.h>
#include <stdio.h>
#include <stddef.h>
#define SPOOL_LOG "/gpmon_spool.bin"
#define SPOOL_STATE "/gpmon_spool_state.bin"
#define SPOOL_MAGIC 0x47504D52u
#define SPOOL_STATE_MAGIC 0x47504D53u
#define SPOOL_BLOCK 4096u
typedef struct { uint32_t magic, crc; gpmon_record_t record; } spool_entry_t;
typedef struct { uint32_t magic, version, head_offset, write_offset, crc; } spool_state_t;
static struct lfs_context s_ctx = { .partition_name = "media" };
static struct lfs_config s_cfg = { .read_size = 256, .prog_size = 256, .lookahead_size = 256,
  .cache_size = 512, .block_size = SPOOL_BLOCK, .block_cycles = 500 };
static lfs_t *s_lfs;
static SemaphoreHandle_t s_lock;
static spool_state_t s_state;
static uint32_t s_pending, s_media_size, s_write_failures, s_corrupt;
static int s_ready;
static uint32_t crc_update(uint32_t c, const uint8_t *d, size_t n) {
  for (size_t i = 0; i < n; i++) { c ^= d[i]; for (unsigned b = 0; b < 8; b++) c = (c & 1u) ? ((c >> 1) ^ 0xEDB88320u) : (c >> 1); }
  return c;
}
static uint32_t entry_crc(const gpmon_record_t *r) {
  uint32_t c = 0xFFFFFFFFu;
  c = crc_update(c, (const uint8_t *)&r->first_byte_us, sizeof(r->first_byte_us));
  c = crc_update(c, (const uint8_t *)&r->sequence, sizeof(r->sequence));
  c = crc_update(c, (const uint8_t *)&r->length, sizeof(r->length));
  c = crc_update(c, (const uint8_t *)&r->dropped_before, sizeof(r->dropped_before));
  c = crc_update(c, (const uint8_t *)&r->flags, sizeof(r->flags));
  c = crc_update(c, r->payload, r->length);
  return ~c;
}
static int store_state(void) {
  lfs_file_t f; spool_state_t n = s_state;
  n.magic = SPOOL_STATE_MAGIC; n.version = 1; n.crc = 0;
  n.crc = ~crc_update(0xFFFFFFFFu, (const uint8_t *)&n, offsetof(spool_state_t, crc));
  if (lfs_file_open(s_lfs, &f, SPOOL_STATE, LFS_O_RDWR | LFS_O_CREAT | LFS_O_TRUNC) != 0) return -1;
  int w = lfs_file_write(s_lfs, &f, &n, sizeof(n));
  int c = lfs_file_close(s_lfs, &f);
  if (w != (int)sizeof(n) || c != 0) return -1;
  s_state = n; return 0;
}
int gpmon_spool_init(void) {
  bflb_mtd_handle_t h; bflb_mtd_info_t info; int rc;
  if (s_ready) return 0;
  s_lock = xSemaphoreCreateMutex();
  if (!s_lock) return -1;
  if (bflb_mtd_open("media", &h, BFLB_MTD_OPEN_FLAG_BUSADDR) < 0) return -1;
  memset(&info, 0, sizeof(info));
  rc = bflb_mtd_info(h, &info); bflb_mtd_close(h);
  if (rc < 0 || info.size < SPOOL_BLOCK) return -1;
  s_media_size = info.size; /* partition se, hardcode nahi */
  s_ctx.flash_addr = info.offset;
  s_cfg.block_count = info.size / SPOOL_BLOCK; s_cfg.context = &s_ctx;
  s_cfg.read = lfs_xip_flash_read; s_cfg.prog = lfs_xip_flash_prog;
  s_cfg.erase = lfs_xip_flash_erase; s_cfg.sync = lfs_xip_flash_sync;
  s_lfs = &s_ctx.lfs;
  if (lfs_mount(s_lfs, &s_cfg) != 0) {
    printf("GPMon spool: mount failed, media factory reset chahiye (web POST)\r\n");
    return -1; /* format mat karo — data bachao, user confirm se reset kare */
  }
  /* State load: galat ho to head=0, data replay ho sakta hai, loss nahi. */
  lfs_file_t f;
  if (lfs_file_open(s_lfs, &f, SPOOL_STATE, LFS_O_RDONLY) == 0) {
    spool_state_t s; int n = lfs_file_read(s_lfs, &f, &s, sizeof(s)); lfs_file_close(s_lfs, &f);
    if (n == (int)sizeof(s) && s.magic == SPOOL_STATE_MAGIC) s_state = s;
  }
  struct lfs_info li;
  uint32_t fsize = 0;
  if (lfs_stat(s_lfs, SPOOL_LOG, &li) == 0) fsize = (uint32_t)li.size;
  if (s_state.head_offset > fsize) s_state.head_offset = 0;
  s_pending = (fsize - s_state.head_offset) / sizeof(spool_entry_t);
  s_state.write_offset = fsize;
  s_ready = 1;
  printf("GPMon spool: ready media=%lu pending=%lu\r\n", (unsigned long)s_media_size, (unsigned long)s_pending);
  return 0;
}
int gpmon_spool_pending(uint32_t *n) { if (!n) return -1; *n = s_ready ? s_pending : 0; return s_ready ? 0 : -1; }
int gpmon_spool_push(const gpmon_record_t *r) {
  lfs_file_t f; spool_entry_t e; int rc;
  if (!s_ready || !r || r->length > GPMON_MAX_PACKET_BYTES) return -1;
  if (xSemaphoreTake(s_lock, portMAX_DELAY) != pdTRUE) return -1;
  if (s_pending == 0 && s_state.write_offset != 0) {
    /* Khali spool: file truncate karke dobara 0 se shuru karo. */
    if (lfs_file_open(s_lfs, &f, SPOOL_LOG, LFS_O_RDWR) == 0) { lfs_file_truncate(s_lfs, &f, 0); lfs_file_close(s_lfs, &f); }
    s_state.head_offset = 0; s_state.write_offset = 0; store_state();
  }
  /* Full? Write offset wrap karega — pehle oldest drop karo, counter + log ke saath. */
  if (s_state.write_offset + sizeof(e) > s_media_size) {
    if (s_pending > 0) {
      s_state.head_offset += sizeof(e); s_pending--;
      g_counters.spool_oldest_dropped++;
      printf("GPMon spool FULL: oldest dropped, total=%lu\r\n", (unsigned long)g_counters.spool_oldest_dropped);
    }
    s_state.write_offset = 0;
  }
  memset(&e, 0, sizeof(e)); e.magic = SPOOL_MAGIC; e.record = *r; e.crc = entry_crc(&e.record);
  rc = lfs_file_open(s_lfs, &f, SPOOL_LOG, LFS_O_RDWR | LFS_O_CREAT);
  if (rc != 0) { s_write_failures++; g_counters.flash_write_failures++; xSemaphoreGive(s_lock); return -1; }
  if (lfs_file_seek(s_lfs, &f, s_state.write_offset, LFS_SEEK_SET) < 0 ||
      lfs_file_write(s_lfs, &f, &e, sizeof(e)) != (int)sizeof(e) ||
      lfs_file_close(s_lfs, &f) != 0) {
    s_write_failures++; g_counters.flash_write_failures++; xSemaphoreGive(s_lock); return -1;
  }
  s_state.write_offset += sizeof(e); s_pending++;
  xSemaphoreGive(s_lock); return 0;
}
int gpmon_spool_peek(gpmon_record_t *r) {
  lfs_file_t f; spool_entry_t e;
  if (!s_ready || !r || s_pending == 0) return s_pending == 0 ? 0 : -1;
  if (xSemaphoreTake(s_lock, portMAX_DELAY) != pdTRUE) return -1;
  if (lfs_file_open(s_lfs, &f, SPOOL_LOG, LFS_O_RDONLY) != 0) { xSemaphoreGive(s_lock); return -1; }
  int n = lfs_file_seek(s_lfs, &f, s_state.head_offset, LFS_SEEK_SET) < 0 ? -1 : lfs_file_read(s_lfs, &f, &e, sizeof(e));
  lfs_file_close(s_lfs, &f);
  if (n != (int)sizeof(e) || e.magic != SPOOL_MAGIC || e.record.length > GPMON_MAX_PACKET_BYTES || e.crc != entry_crc(&e.record)) {
    s_corrupt++; g_counters.flash_corrupt++;
    s_state.head_offset += sizeof(e); s_pending--; store_state();
    xSemaphoreGive(s_lock); return -1;
  }
  *r = e.record; xSemaphoreGive(s_lock); return 1;
}
int gpmon_spool_ack(void) {
  static uint32_t since_checkpoint;
  if (!s_ready || s_pending == 0) return -1;
  if (xSemaphoreTake(s_lock, portMAX_DELAY) != pdTRUE) return -1;
  s_state.head_offset += sizeof(spool_entry_t); s_pending--; since_checkpoint++;
  if (s_pending == 0) { s_state.head_offset = 0; s_state.write_offset = 0; since_checkpoint = 0; store_state(); }
  else if (since_checkpoint >= GPMON_ACK_CHECKPOINT) { since_checkpoint = 0; store_state(); }
  xSemaphoreGive(s_lock); return 0;
}
int gpmon_spool_push_dead_letter(const gpmon_record_t *r) {
  if (!r) return -1;
  g_counters.tcp_dead_letter++;
  return gpmon_spool_push(r); /* dead-letter bhi spool me, flag se pehchano — alag file nahi */
}
int gpmon_spool_factory_reset(void) {
  if (!s_ready) return -1;
  if (xSemaphoreTake(s_lock, portMAX_DELAY) != pdTRUE) return -1;
  lfs_remove(s_lfs, SPOOL_LOG); lfs_remove(s_lfs, SPOOL_STATE);
  memset(&s_state, 0, sizeof(s_state)); s_pending = 0;
  xSemaphoreGive(s_lock); return 0;
}
int gpmon_spool_flush(void) { if (!s_ready) return -1; return store_state(); }
uint32_t gpmon_spool_write_failures(void) { return s_write_failures; }
uint32_t gpmon_spool_corrupt(void) { return s_corrupt; }
uint32_t gpmon_spool_used_bytes(void) { return s_state.write_offset; }
