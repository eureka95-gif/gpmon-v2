/* tcp_sender.c — v2 frame banao, TCP se bhejo, ACK ka wait karo, retry limit.
   Kya karta hai: gpmon_seq_next (blocks of 100, LittleFS), v2 frame + header/payload CRC,
   ACK CRC + epoch sanity, per-record retry 5 / 30 s, phir dead-letter.
   Chahiye: queue.h (claim API) + flash_spool.h + web.h (server config) + hal.h (MAC TODO).
   Dusre project me copy karo: server config source aur port badlo, frame format mat badlo.
   NOTE: ye task prio 8 hai, capture (12) se neeche — slow network capture ko block nahi karta. */
#include "tcp_sender.h"
#include "flash_spool.h"
#include "web.h"
#include "counters.h"
#include "hal.h"
#include "FreeRTOS.h"
#include "task.h"
#include "bflb_mtimer.h"
#include "bflb_sec_trng.h"
#include "lfs_kv.h"
#include <lwip/sockets.h>
#include <lwip/inet.h>
#include <string.h>
#include <stdio.h>
static uint8_t s_dev[4];
static uint64_t s_epoch_base, s_uptime_base; static int s_epoch_valid;
static uint32_t s_next_seq, s_seq_limit; static int s_seq_ready;
static volatile uint64_t s_last_activity_us;
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32(uint8_t *p, uint32_t v) { p[0]=(uint8_t)(v>>24); p[1]=(uint8_t)(v>>16); p[2]=(uint8_t)(v>>8); p[3]=(uint8_t)v; }
static uint32_t get32(const uint8_t *p) { return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3]; }
static void put64(uint8_t *p, uint64_t v) { for (int i=0;i<8;i++) p[i]=(uint8_t)(v>>(56-8*i)); }
static uint64_t get64(const uint8_t *p) { uint64_t v=0; for(int i=0;i<8;i++) v=(v<<8)|p[i]; return v; }
int gpmon_seq_init(void) {
  /* TODO: lfs_kv load/save — blocks of 100. Yahan RAM me 0 se start, port par KV jodo. */
  uint8_t mac[6];
  if (hal_get_mac(mac) == 0) memcpy(s_dev, mac + 2, 4);
  else { uint32_t r = hal_random_u32(); memcpy(s_dev, &r, 4); } /* TODO: MAC fail ho to boot rokna ya random? */
  s_next_seq = 0; s_seq_limit = GPMON_SEQ_BLOCK; s_seq_ready = 1; return 0;
}
int gpmon_seq_ready(void) { return s_seq_ready; }
int gpmon_seq_next(uint32_t *out) {
  if (!s_seq_ready || !out) return -1;
  if (s_next_seq == s_seq_limit) { s_seq_limit += GPMON_SEQ_BLOCK; /* TODO: persist */ }
  *out = s_next_seq++; return 0;
}
void gpmon_tcp_device_id(uint8_t out[4]) { memcpy(out, s_dev, 4); }
uint64_t gpmon_tcp_last_activity_us(void) { return s_last_activity_us; }
size_t gpmon_make_v2_frame(const gpmon_record_t *r, const uint8_t dev[4], uint64_t epoch, uint8_t *frame) {
  uint64_t ep = epoch;
  memcpy(frame, "GPM1", 4); frame[4] = 2; frame[5] = 1; frame[6] = r->flags; frame[7] = r->source_id;
  memcpy(frame + 8, dev, 4); put32(frame + 12, r->sequence); put16(frame + 16, r->length);
  put16(frame + 18, r->dropped_before); put16(frame + 20, r->total_length);
  put64(frame + 22, ep); put64(frame + 30, r->first_byte_us);
  put32(frame + 38, gpmon_crc32(frame, 38));
  put32(frame + 42, gpmon_crc32(r->payload, r->length));
  memcpy(frame + 46, r->payload, r->length);
  return 46u + r->length;
}
int gpmon_check_v2_ack(const uint8_t *ack, const gpmon_record_t *r, const uint8_t dev[4], uint64_t *epoch_out, uint64_t last_epoch) {
  uint64_t ep;
  if (!ack || !r || !epoch_out) return -1;
  if (memcmp(ack, "GPM1", 4) != 0 || ack[4] != 2 || ack[5] != 2) return -1;
  if (memcmp(ack + 6, dev, 4) != 0 || get32(ack + 10) != r->sequence) return -1;
  if (get32(ack + 22) != gpmon_crc32(ack, 22)) return -1;
  ep = get64(ack + 14);
  if (ep == 0) return -1;
  if (last_epoch != 0 && (ep > last_epoch + 86400ull || ep + 86400ull < last_epoch)) return -1;
  *epoch_out = ep; return 0;
}
static int send_all(int fd, const uint8_t *d, size_t n) { size_t done=0; while(done<n){int k=send(fd,d+done,n-done,0); if(k<=0) return -1; done+=(size_t)k;} return 0; }
static int recv_all(int fd, uint8_t *d, size_t n) { size_t done=0; while(done<n){int k=recv(fd,d+done,n-done,0); if(k<=0) return -1; done+=(size_t)k;} return 0; }
static int connect_server(const gpmon_server_cfg_t *cfg) {
  struct sockaddr_in a; struct timeval t={3,0}; int fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
  if (fd<0) return -1;
  setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof(t)); setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof(t));
  memset(&a,0,sizeof(a)); a.sin_family=AF_INET; a.sin_port=htons(cfg->port); a.sin_addr.s_addr=inet_addr(cfg->ip);
  if (a.sin_addr.s_addr==INADDR_NONE || connect(fd,(struct sockaddr*)&a,sizeof(a))!=0){ close(fd); return -1; }
  return fd;
}
/* Sender task: flash pehle, RAM baad me. Ek record, 5 retry / 30 s, phir dead-letter. */
void gpmon_tcp_task(void *arg) {
  gpmon_queue_t *q = (gpmon_queue_t *)arg;
  uint8_t frame[46u + GPMON_MAX_PACKET_BYTES]; uint8_t ack[GPMON_V2_ACK_SIZE];
  gpmon_server_cfg_t cfg; int fd=-1; char cip[16]=""; uint16_t cport=0;
  if (!q) vTaskDelete(NULL);
  while (!gpmon_seq_ready()) vTaskDelay(pdMS_TO_TICKS(100));
  for (;;) {
    gpmon_record_t rec; int from_flash=0; uint32_t fp=0;
    gpmon_spool_pending(&fp);
    if (fp && gpmon_spool_peek(&rec) == 1) from_flash=1;
    else if (!gpmon_queue_claim_head(q, &rec)) { vTaskDelay(pdMS_TO_TICKS(2)); continue; }
    if (rec.length > GPMON_MAX_PACKET_BYTES) { if(from_flash) gpmon_spool_ack(); else gpmon_queue_finish_claim(q); continue; }
    uint64_t ep = s_epoch_valid ? s_epoch_base + (bflb_mtimer_get_time_us()-s_uptime_base)/1000000ull : 0;
    size_t flen = gpmon_make_v2_frame(&rec, s_dev, ep, frame);
    int ok=0; uint32_t tries=0; uint64_t start_ms=hal_millis();
    while (tries < GPMON_MAX_RETRIES && hal_millis()-start_ms < GPMON_RETRY_WINDOW_MS) {
      tries++; g_counters.tcp_retries++;
      if (gpmon_server_cfg_get(&cfg)<0 || !cfg.ip[0] || !cfg.port) { vTaskDelay(pdMS_TO_TICKS(2000)); break; }
      if (fd>=0 && (strcmp(cfg.ip,cip)!=0 || cfg.port!=cport)) { close(fd); fd=-1; }
      if (fd<0) { fd=connect_server(&cfg); if(fd<0){ vTaskDelay(pdMS_TO_TICKS(2000)); break; } strncpy(cip,cfg.ip,sizeof(cip)-1); cport=cfg.port; }
      uint64_t server_ep;
      if (send_all(fd,frame,flen)==0 && recv_all(fd,ack,sizeof(ack))==0 &&
          gpmon_check_v2_ack(ack,&rec,s_dev,&server_ep,s_epoch_valid?s_epoch_base:0)==0) {
        s_epoch_base=server_ep; s_uptime_base=bflb_mtimer_get_time_us(); s_epoch_valid=1; ok=1; break;
      }
      close(fd); fd=-1; vTaskDelay(pdMS_TO_TICKS(1000));
    }
    s_last_activity_us = bflb_mtimer_get_time_us();
    if (ok) { if(from_flash) gpmon_spool_ack(); else gpmon_queue_finish_claim(q); }
    else {
      /* Retry khatam: dead-letter (flash) me park karo, agle record par jao. Head block nahi. */
      if(!from_flash){ gpmon_queue_finish_claim(q); gpmon_spool_push_dead_letter(&rec); }
      else { gpmon_spool_ack(); gpmon_spool_push_dead_letter(&rec); }
      printf("TCP: seq=%lu dead-letter after %lu tries\r\n",(unsigned long)rec.sequence,(unsigned long)tries);
    }
  }
}
