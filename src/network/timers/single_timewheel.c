#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <AvailabilityMacros.h>
#include <mach/mach.h>
#include <mach/task.h>
#include <sys/time.h>
#endif

#define MAX_TIMER ((1 << 17) - 1)
#define MAX_CONN ((1 << 16) - 1)

typedef struct conn_node {
  uint8_t used; // 引用计数，当前时间片内该连接剩余的心跳包数量
  int id;       // fd
} conn_node_t;

typedef struct timer_node {
  struct timer_node *next; // 下一个节点
  struct conn_node *node;  // 所属连接
  uint32_t idx;
} timer_node_t;

static timer_node_t timer_nodes[MAX_TIMER] = {0};
static conn_node_t conn_nodes[MAX_CONN] = {0};
static uint32_t t_iter = 0;
static uint32_t c_iter = 0;

// 未检测定时任务数是否超过 MAX_TIMER
static timer_node_t *get_timer_node(void) {
  t_iter++;
  while (timer_nodes[t_iter & MAX_TIMER].idx > 0) {
    t_iter++;
  }
  timer_nodes[t_iter].idx = t_iter;
  return &timer_nodes[t_iter];
}

// 未检测连接数是否超过 MAX_CONN
static conn_node_t *get_conn_node(void) {
  c_iter++;
  while (conn_nodes[c_iter & MAX_CONN].used > 0) {
    c_iter++;
  }
  return &conn_nodes[c_iter];
}

#define TW_SIZE 16
#define EXPIRE 10
#define TW_MASK (TW_SIZE - 1)
static uint32_t tick = 0;

typedef struct link_list {
  timer_node_t head; // 哨兵头节点，方便遍历
  timer_node_t *tail; // 方便尾部追加
} link_list_t;

static void add_conn(link_list_t *tw, conn_node_t *cnode, int delay) {
  link_list_t *list = &tw[((int32_t)tick + EXPIRE + delay) & TW_MASK];
  timer_node_t *tnode = get_timer_node();
  cnode->used++;
  tnode->node = cnode;
  list->tail->next = tnode;
  list->tail = tnode;
  tnode->next = NULL;
}

static void link_clear(link_list_t *list) {
  list->head.next = NULL;
  list->tail = &(list->head);
}

static void check_conn(link_list_t *tw) {
  int32_t itick = (int32_t)tick;
  tick++;
  link_list_t *list = &tw[itick & TW_MASK];
  timer_node_t *current = list->head.next;
  while (current) {
    timer_node_t *temp = current;
    current = current->next;
    conn_node_t *cn = temp->node;
    cn->used--;
    temp->idx = 0;
    if (cn->used == 0) {
      printf("fd:%d 连接超时\n", cn->id);
      temp->next = NULL;
      continue;
    }
    printf("fd:%d 剩余引用:%d\n", cn->id, cn->used);
  }
  link_clear(list);
}

static time_t current_time(void) {
  time_t t;
#if !defined(__APPLE__) || defined(AVAILABLE_MAC_OS_X_VERSION_10_12_AND_LATER)
  struct timespec ti;
  clock_gettime(CLOCK_MONOTONIC, &ti);
  t = (time_t)ti.tv_sec;
#else
  struct timeval tv;
  gettimeofday(&tv, NULL);
  t = (time_t)tv.tv_sec;
#endif
  return t;
}

int main(void) {
  memset(timer_nodes, 0, MAX_TIMER * sizeof(timer_node_t));
  memset(conn_nodes, 0, MAX_CONN * sizeof(conn_node_t));

  // 初始化时间轮链表
  link_list_t tw[TW_SIZE];
  memset(tw, 0, TW_SIZE * sizeof(link_list_t));
  for (int i = 0; i < TW_SIZE; i++) {
    link_clear(&tw[i]);
  }

  // 起始时间为 0 秒，delay 不能超过 EXPIRE
  {
    conn_node_t *node = get_conn_node();
    node->id = 10001;
    add_conn(tw, node, 0);
    add_conn(tw, node, 5);
  }

  {
    conn_node_t *node = get_conn_node();
    node->id = 10002;
    add_conn(tw, node, 0);
  }

  {
    conn_node_t *node = get_conn_node();
    node->id = 10003;
    add_conn(tw, node, 3);
  }

  time_t start = current_time();
  for (;;) {
    time_t now = current_time();
    if (now - start > 0) {
      for (time_t i = 0; i < now - start; i++)
        check_conn(tw);
      start = now;
      printf("检查连接 tick:%u\n", tick);
    }
    // 时间精度为 1 秒，这里每 20ms 轮询一次；check_conn 本身耗时会使精度逐渐变差
    usleep(20000);
  }
  return 0;
}
