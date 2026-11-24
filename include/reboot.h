/* reboot.h — reboot API. Dekho reboot.c top comment. Chahiye: kuch nahi. */
#ifndef GPMON_REBOOT_H
#define GPMON_REBOOT_H
/* Flush spool+seq, close TCP, reply already sent by caller, reset after ~800ms. */
void gpmon_reboot_request(void); /* schedules reset, returns immediately */
void gpmon_reboot_now(void); /* flush + SDK reset, does not return */
#endif
