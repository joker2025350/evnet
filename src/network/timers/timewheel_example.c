#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include "timewheel.h"

#define THREAD_COUNT 2

struct context {
  int quit;
  int thread;
};

struct thread_param {
  struct context *ctx;
  int id;
};

static struct context ctx = {0};

static void do_timer(timer_node_t *node) {
  printf("do_timer 到期: %u - 线程: %d\n", node->expire, node->id);
  add_timer(100, do_timer, node->id);
}

static void do_clock(timer_node_t *node) {
  static int count;
  count++;
  printf("--- 计数 = %d ---\n", count);
  add_timer(100, do_clock, node->id);
}

static void *thread_worker(void *p) {
  struct thread_param *tp = p;
  int id = tp->id;
  struct context *context = tp->ctx;
  int expire = rand() % 200;
  add_timer(expire, do_timer, id);
  while (!context->quit) {
    usleep(1000);
  }
  printf("线程 %d 退出\n", id);
  return NULL;
}

static void do_quit(timer_node_t *node) {
  (void)node;
  ctx.quit = 1;
}

int main(void) {
  srand((unsigned int)time(NULL));
  ctx.thread = THREAD_COUNT;
  pthread_t pid[THREAD_COUNT];

  init_timer();
  add_timer(6000, do_quit, 100);
  add_timer(0, do_clock, 100);
  struct thread_param task_thread_p[THREAD_COUNT];
  int i;
  for (i = 0; i < ctx.thread; i++) {
    task_thread_p[i].id = i;
    task_thread_p[i].ctx = &ctx;
    if (pthread_create(&pid[i], NULL, thread_worker, &task_thread_p[i])) {
      fprintf(stderr, "创建线程失败\n");
      exit(1);
    }
  }

  while (!ctx.quit) {
    expire_timer();
    usleep(250);
  }
  clear_timer();
  for (i = 0; i < ctx.thread; i++) {
    pthread_join(pid[i], NULL);
  }
  printf("所有线程已退出\n");
  return 0;
}
