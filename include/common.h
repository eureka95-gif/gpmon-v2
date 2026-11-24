/* common.h — shared types + constants + CRC32.
   Kya karta hai: gpmon_record_t, flags, limits, gpmon_crc32().
   Chahiye: kuch nahi. Dusre project me copy karo: limits badlo. */
#ifndef GPMON_COMMON_H
#define GPMON_COMMON_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define GPMON_VERSION_STR "GPMon v2.0_24112026"
#define GPMON_UART_BAUD 115200u
#define GPMON_UART1_RX_PIN 11u
#define GPMON_UART1_TX_PIN 12u
#define GPMON_UART0_RX_PIN 7u
#define GPMON_UART0_TX_PIN 16u
#define GPMON_FRAME_GAP_US 100000ull
#define GPMON_MAX_PACKET_BYTES 80u
#define GPMON_QUEUE_TARGET_BYTES (50u * 1024u)
#define GPMON_SPILL_THRESHOLD 350u
#define GPMON_RING_SIZE 1024u
#define GPMON_TCP_PORT_DEFAULT 9100u
#define GPMON_MAX_RETRIES 5u
#define GPMON_RETRY_WINDOW_MS 30000u
#define GPMON_SEQ_BLOCK 100u
#define GPMON_ACK_CHECKPOINT 16u
/* flags */
#define GPMON_FLAG_TRUNCATED 0x01u
#define GPMON_FLAG_UART_ERROR 0x02u
#define GPMON_FLAG_LOSS_BEFORE 0x04u
typedef struct {
  uint64_t first_byte_us;
  uint32_t sequence;
  uint16_t length;         /* payload length actually stored, <=80 */
  uint16_t total_length;   /* bytes received before truncation, saturate */
  uint16_t dropped_before;
  uint8_t flags;
  uint8_t source_id; /* 0 daughter, 1 main */
  uint8_t payload[GPMON_MAX_PACKET_BYTES];
} gpmon_record_t;
uint32_t gpmon_crc32(const uint8_t *data, size_t len);
#endif
