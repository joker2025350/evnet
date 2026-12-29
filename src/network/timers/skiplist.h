#ifndef EVNET_SKIPLIST_H
#define EVNET_SKIPLIST_H

/* 跳表节点层数上限，可容纳 2^64 个元素 */
#define ZSKIPLIST_MAXLEVEL 32
#define ZSKIPLIST_P 0.25

typedef struct zskiplistNode zskiplistNode;
typedef void (*handler_pt)(zskiplistNode *node);

struct zskiplistNode {
  unsigned long score; // 时间戳
  handler_pt handler;
  struct zskiplistLevel {
    struct zskiplistNode *forward;
  } level[];
};

typedef struct zskiplist {
  struct zskiplistNode *header;
  int length;
  int level;
} zskiplist;

zskiplist *zslCreate(void);
void zslFree(zskiplist *zsl);
zskiplistNode *zslInsert(zskiplist *zsl, unsigned long score, handler_pt func);
zskiplistNode *zslMin(zskiplist *zsl);
void zslDeleteHead(zskiplist *zsl);
void zslDelete(zskiplist *zsl, zskiplistNode *zn);

void zslPrint(zskiplist *zsl);
#endif
