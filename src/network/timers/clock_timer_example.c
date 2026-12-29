#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include "clock_timer.h"

static void do_timer(timer_node_t *node) {
  (void)node;
  printf("定时器到期 now_time:%lu\n", (unsigned long)now_time());
}

int stop = 0;

int main(void) {
  init_timer();
  add_timer(3, do_timer);
  check_timer(&stop);
  clear_timer();
  return 0;
}
