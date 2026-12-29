#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <AvailabilityMacros.h>
#include <mach/mach.h>
#include <mach/task.h>
#include <sys/time.h>
#endif
#include "skiplist.h"

static uint32_t current_time(void) {
  uint32_t t;
#if !defined(__APPLE__) || defined(AVAILABLE_MAC_OS_X_VERSION_10_12_AND_LATER)
  struct timespec ti;
  clock_gettime(CLOCK_MONOTONIC, &ti);
  t = (uint32_t)ti.tv_sec * 1000;
  t += (uint32_t)(ti.tv_nsec / 1000000);
#else
  struct timeval tv;
  gettimeofday(&tv, NULL);
  t = (uint32_t)tv.tv_sec * 1000;
  t += (uint32_t)(tv.tv_usec / 1000);
#endif
  return t;
}

static zskiplist *init_timer(void) { return zslCreate(); }

static zskiplistNode *add_timer(zskiplist *zsl, uint32_t msec, handler_pt func) {
  msec += current_time();
  printf("添加定时器，到期时刻 msec = %u\n", msec);
  return zslInsert(zsl, msec, func);
}

static void del_timer(zskiplist *zsl, zskiplistNode *zn) { zslDelete(zsl, zn); }

static void expire_timer(zskiplist *zsl) {
  zskiplistNode *x;
  uint32_t now = current_time();
  for (;;) {
    x = zslMin(zsl);
    if (!x)
      break;
    if (x->score > now)
      break;
    printf("定时器到期 time=%lu, now = %u\n", x->score, now);
    x->handler(x);
    zslDeleteHead(zsl);
  }
}

static void print_hello(zskiplistNode *zn) { printf("定时器到期 time = %lu\n", zn->score); }

int main(void) {
  zskiplist *zsl = init_timer();
  add_timer(zsl, 3010, print_hello);
  add_timer(zsl, 4004, print_hello);
  zskiplistNode *zn = add_timer(zsl, 3005, print_hello);
  del_timer(zsl, zn);
  add_timer(zsl, 5008, print_hello);
  add_timer(zsl, 7003, print_hello);
  // zslPrint(zsl);
  for (;;) {
    expire_timer(zsl);
    usleep(10000);
  }
  return 0;
}
