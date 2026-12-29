#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <string.h>
#include <sys/epoll.h>
#include "rbtree_timer.h"

static void hello_world(timer_entry_t *te) { printf("定时器到期 time = %u\n", te->rbnode.key); }

int main(void) {
  init_timer();

  add_timer(3000, hello_world);

  int epfd = epoll_create(1);
  struct epoll_event events[512];

  for (;;) {
    int nearest = find_nearest_expire_timer();
    int n = epoll_wait(epfd, events, 512, nearest);
    for (int i = 0; i < n; i++) {
    }
    expire_timer();
  }
  return 0;
}
