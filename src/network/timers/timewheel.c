#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "spinlock.h"
#include "timewheel.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#if defined(__APPLE__)
#include <AvailabilityMacros.h>
#include <mach/mach.h>
#include <mach/task.h>
#include <sys/time.h>
#else
#include <time.h>
#endif

typedef struct link_list {
  timer_node_t head;
  timer_node_t *tail;
} link_list_t;

typedef struct timer {
  link_list_t near[TIME_NEAR];
  link_list_t t[4][TIME_LEVEL];
  struct spinlock lock;
  uint32_t time;
  uint64_t current;
  uint64_t current_point;
} s_timer_t;

static s_timer_t *TI = NULL;

static timer_node_t *link_clear(link_list_t *list) {
  timer_node_t *ret = list->head.next;
  list->head.next = 0;
  list->tail = &(list->head);

  return ret;
}

static void link(link_list_t *list, timer_node_t *node) {
  list->tail->next = node;
  list->tail = node;
  node->next = 0;
}

static void add_node(s_timer_t *T, timer_node_t *node) {
  uint32_t expire = node->expire;
  uint32_t cur_time = T->time;
  uint32_t msec = expire - cur_time;
  if (msec < TIME_NEAR) { // [0, 0x100)
    link(&T->near[expire & TIME_NEAR_MASK], node);
  } else if (msec < (1u << (TIME_NEAR_SHIFT + TIME_LEVEL_SHIFT))) { // [0x100, 0x4000)
    link(&T->t[0][(expire >> TIME_NEAR_SHIFT) & TIME_LEVEL_MASK], node);
  } else if (msec < (1u << (TIME_NEAR_SHIFT + 2 * TIME_LEVEL_SHIFT))) { // [0x4000, 0x100000)
    link(&T->t[1][(expire >> (TIME_NEAR_SHIFT + TIME_LEVEL_SHIFT)) & TIME_LEVEL_MASK], node);
  } else if (msec < (1u << (TIME_NEAR_SHIFT + 3 * TIME_LEVEL_SHIFT))) { // [0x100000, 0x4000000)
    link(&T->t[2][(expire >> (TIME_NEAR_SHIFT + 2 * TIME_LEVEL_SHIFT)) & TIME_LEVEL_MASK], node);
  } else { // [0x4000000, 0xffffffff]
    link(&T->t[3][(expire >> (TIME_NEAR_SHIFT + 3 * TIME_LEVEL_SHIFT)) & TIME_LEVEL_MASK], node);
  }
}

timer_node_t *add_timer(int msec, handler_pt func, int threadid) {
  timer_node_t *node = (timer_node_t *)malloc(sizeof(*node));
  spinlock_lock(&TI->lock);
  node->expire = (uint32_t)msec + TI->time;
  node->callback = func;
  node->id = threadid;
  if (msec <= 0) {
    spinlock_unlock(&TI->lock);
    node->callback(node);
    free(node);
    return NULL;
  }
  add_node(TI, node);
  spinlock_unlock(&TI->lock);
  return node;
}

static void move_list(s_timer_t *T, int level, int idx) {
  timer_node_t *current = link_clear(&T->t[level][idx]);
  while (current) {
    timer_node_t *temp = current->next;
    add_node(T, current);
    current = temp;
  }
}

static void timer_shift(s_timer_t *T) {
  uint32_t mask = TIME_NEAR;
  uint32_t ct = ++T->time;
  if (ct == 0) {
    move_list(T, 3, 0);
  } else {
    // ct / 256
    uint32_t shifted = ct >> TIME_NEAR_SHIFT;
    int i = 0;
    // ct % 256 == 0
    while ((ct & (mask - 1)) == 0) {
      int idx = (int)(shifted & TIME_LEVEL_MASK);
      if (idx != 0) {
        move_list(T, i, idx);
        break;
      }
      mask <<= TIME_LEVEL_SHIFT;
      shifted >>= TIME_LEVEL_SHIFT;
      ++i;
    }
  }
}

static void dispatch_list(timer_node_t *current) {
  do {
    timer_node_t *temp = current;
    current = current->next;
    if (temp->cancel == 0)
      temp->callback(temp);
    free(temp);
  } while (current);
}

static void timer_execute(s_timer_t *T) {
  uint32_t idx = T->time & TIME_NEAR_MASK;

  while (T->near[idx].head.next) {
    timer_node_t *current = link_clear(&T->near[idx]);
    spinlock_unlock(&T->lock);
    dispatch_list(current);
    spinlock_lock(&T->lock);
  }
}

static void timer_update(s_timer_t *T) {
  spinlock_lock(&T->lock);
  timer_execute(T);
  timer_shift(T);
  timer_execute(T);
  spinlock_unlock(&T->lock);
}

void del_timer(timer_node_t *node) { node->cancel = 1; }

static s_timer_t *timer_create_timer(void) {
  s_timer_t *r = (s_timer_t *)malloc(sizeof(s_timer_t));
  memset(r, 0, sizeof(*r));
  int i, j;
  for (i = 0; i < TIME_NEAR; i++) {
    link_clear(&r->near[i]);
  }
  for (i = 0; i < 4; i++) {
    for (j = 0; j < TIME_LEVEL; j++) {
      link_clear(&r->t[i][j]);
    }
  }
  spinlock_init(&r->lock);
  r->current = 0;
  return r;
}

static uint64_t gettime(void) {
  uint64_t t;
#if !defined(__APPLE__) || defined(AVAILABLE_MAC_OS_X_VERSION_10_12_AND_LATER)
  struct timespec ti;
  clock_gettime(CLOCK_MONOTONIC, &ti);
  t = (uint64_t)ti.tv_sec * 1000;
  t += (uint64_t)(ti.tv_nsec / 1000000);
  // 1ns = 1/1000000000 s = 1/1000000 ms
#else
  struct timeval tv;
  gettimeofday(&tv, NULL);
  t = (uint64_t)tv.tv_sec * 100;
  t += (uint64_t)(tv.tv_usec / 10000);
#endif
  return t;
}

void expire_timer(void) {
  uint64_t cp = gettime();
  if (cp != TI->current_point) {
    uint32_t diff = (uint32_t)(cp - TI->current_point);
    TI->current_point = cp;
    uint32_t i;
    for (i = 0; i < diff; i++) {
      timer_update(TI);
    }
  }
}

void init_timer(void) {
  TI = timer_create_timer();
  TI->current_point = gettime();
}

void clear_timer(void) {
  int i, j;
  for (i = 0; i < TIME_NEAR; i++) {
    link_list_t *list = &TI->near[i];
    timer_node_t *current = list->head.next;
    while (current) {
      timer_node_t *temp = current;
      current = current->next;
      free(temp);
    }
    link_clear(&TI->near[i]);
  }
  for (i = 0; i < 4; i++) {
    for (j = 0; j < TIME_LEVEL; j++) {
      link_list_t *list = &TI->t[i][j];
      timer_node_t *current = list->head.next;
      while (current) {
        timer_node_t *temp = current;
        current = current->next;
        free(temp);
      }
      link_clear(&TI->t[i][j]);
    }
  }
}
