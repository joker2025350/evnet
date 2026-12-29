#include "min_heap.h"

#define MIN_HEAP_NULL_IDX ((uint32_t)-1)

#define min_heap_elem_greater(a, b) ((a)->time > (b)->time)

void min_heap_ctor_(min_heap_t *s) {
  s->p = 0;
  s->n = 0;
  s->a = 0;
}

void min_heap_dtor_(min_heap_t *s) {
  if (s->p)
    free(s->p);
}

void min_heap_elem_init_(timer_entry_t *e) { e->min_heap_idx = MIN_HEAP_NULL_IDX; }

int min_heap_empty_(min_heap_t *s) { return 0u == s->n; }

unsigned min_heap_size_(min_heap_t *s) { return s->n; }

timer_entry_t *min_heap_top_(min_heap_t *s) { return s->n ? *s->p : 0; }

int min_heap_push_(min_heap_t *s, timer_entry_t *e) {
  if (min_heap_reserve_(s, s->n + 1))
    return -1;
  min_heap_shift_up_(s, s->n++, e);
  return 0;
}

timer_entry_t *min_heap_pop_(min_heap_t *s) {
  if (s->n) {
    timer_entry_t *e = *s->p;
    min_heap_shift_down_(s, 0u, s->p[--s->n]);
    e->min_heap_idx = MIN_HEAP_NULL_IDX;
    return e;
  }
  return 0;
}

int min_heap_elt_is_top_(const timer_entry_t *e) { return e->min_heap_idx == 0; }

int min_heap_erase_(min_heap_t *s, timer_entry_t *e) {
  if (MIN_HEAP_NULL_IDX != e->min_heap_idx) {
    timer_entry_t *last = s->p[--s->n];
    unsigned parent = (e->min_heap_idx - 1) / 2;
    /* 用堆中最后一个元素替换被删除元素。替换后该元素可能小于父节点，
       需要上移；也可能大于某个子节点，需要下移。子节点原本不小于父节点，
       两种调整不会同时需要。 */
    if (e->min_heap_idx > 0 && min_heap_elem_greater(s->p[parent], last))
      min_heap_shift_up_unconditional_(s, e->min_heap_idx, last);
    else
      min_heap_shift_down_(s, e->min_heap_idx, last);
    e->min_heap_idx = MIN_HEAP_NULL_IDX;
    return 0;
  }
  return -1;
}

int min_heap_adjust_(min_heap_t *s, timer_entry_t *e) {
  if (MIN_HEAP_NULL_IDX == e->min_heap_idx) {
    return min_heap_push_(s, e);
  } else {
    unsigned parent = (e->min_heap_idx - 1) / 2;
    /* 元素键值变化后，按需要上移或下移，两者不会同时发生。 */
    if (e->min_heap_idx > 0 && min_heap_elem_greater(s->p[parent], e))
      min_heap_shift_up_unconditional_(s, e->min_heap_idx, e);
    else
      min_heap_shift_down_(s, e->min_heap_idx, e);
    return 0;
  }
}

int min_heap_reserve_(min_heap_t *s, unsigned n) {
  if (s->a < n) {
    timer_entry_t **p;
    unsigned a = s->a ? s->a * 2 : 8;
    if (a < n)
      a = n;
    if (!(p = (timer_entry_t **)realloc(s->p, a * sizeof *p)))
      return -1;
    s->p = p;
    s->a = a;
  }
  return 0;
}

void min_heap_shift_up_unconditional_(min_heap_t *s, unsigned hole_index, timer_entry_t *e) {
  unsigned parent = (hole_index - 1) / 2;
  do {
    (s->p[hole_index] = s->p[parent])->min_heap_idx = hole_index;
    hole_index = parent;
    parent = (hole_index - 1) / 2;
  } while (hole_index && min_heap_elem_greater(s->p[parent], e));
  (s->p[hole_index] = e)->min_heap_idx = hole_index;
}

void min_heap_shift_up_(min_heap_t *s, unsigned hole_index, timer_entry_t *e) {
  unsigned parent = (hole_index - 1) / 2;
  while (hole_index && min_heap_elem_greater(s->p[parent], e)) {
    (s->p[hole_index] = s->p[parent])->min_heap_idx = hole_index;
    hole_index = parent;
    parent = (hole_index - 1) / 2;
  }
  (s->p[hole_index] = e)->min_heap_idx = hole_index;
}

void min_heap_shift_down_(min_heap_t *s, unsigned hole_index, timer_entry_t *e) {
  unsigned min_child = 2 * (hole_index + 1);
  while (min_child <= s->n) {
    min_child -= min_child == s->n || min_heap_elem_greater(s->p[min_child], s->p[min_child - 1]);
    if (!(min_heap_elem_greater(e, s->p[min_child])))
      break;
    (s->p[hole_index] = s->p[min_child])->min_heap_idx = hole_index;
    hole_index = min_child;
    min_child = 2 * (hole_index + 1);
  }
  (s->p[hole_index] = e)->min_heap_idx = hole_index;
}
