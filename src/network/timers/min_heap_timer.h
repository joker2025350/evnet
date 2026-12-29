#ifndef EVNET_MIN_HEAP_TIMER_H
#define EVNET_MIN_HEAP_TIMER_H

#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#if defined(__APPLE__)
#include <AvailabilityMacros.h>
#include <mach/mach.h>
#include <mach/task.h>
#include <sys/time.h>
#else
#include <time.h>
#endif

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "min_heap.h"

static min_heap_t min_heap;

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

void init_timer(void);
timer_entry_t *add_timer(uint32_t msec, timer_handler_pt callback);
bool del_timer(timer_entry_t *e);
int find_nearest_expire_timer(void);
void expire_timer(void);

void init_timer(void) { min_heap_ctor_(&min_heap); }

timer_entry_t *add_timer(uint32_t msec, timer_handler_pt callback) {
  timer_entry_t *te = (timer_entry_t *)malloc(sizeof(*te));
  if (!te) {
    return NULL;
  }
  memset(te, 0, sizeof(timer_entry_t));

  te->handler = callback;
  te->time = current_time() + msec;

  if (0 != min_heap_push_(&min_heap, te)) {
    free(te);
    return NULL;
  }
  printf("添加定时器 time = %u now = %u\n", te->time, current_time());
  return te;
}

bool del_timer(timer_entry_t *e) { return 0 == min_heap_erase_(&min_heap, e); }

int find_nearest_expire_timer(void) {
  timer_entry_t *te = min_heap_top_(&min_heap);
  if (!te)
    return -1;
  int diff = (int)te->time - (int)current_time();
  return diff > 0 ? diff : 0;
}

void expire_timer(void) {
  uint32_t cur = current_time();
  for (;;) {
    timer_entry_t *te = min_heap_top_(&min_heap);
    if (!te)
      break;
    if (te->time > cur)
      break;
    te->handler(te);
    min_heap_pop_(&min_heap);
    free(te);
  }
}

#endif // EVNET_MIN_HEAP_TIMER_H
