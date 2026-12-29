#ifndef EVNET_CLOCK_TIMER_H
#define EVNET_CLOCK_TIMER_H
#include <stddef.h>
#include <stdint.h>
#include <time.h>

typedef struct timer_node timer_node_t;
typedef void (*handler_pt)(struct timer_node *node);
struct timer_node {
  struct timer_node *next;
  uint32_t expire;
  handler_pt callback;
  uint8_t cancel;
};

void init_timer(void);
timer_node_t *add_timer(int delay, handler_pt func);
void del_timer(timer_node_t *node);
void check_timer(int *stop);
void clear_timer(void);
time_t now_time(void);

#endif
