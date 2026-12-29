#ifndef EVNET_SPINLOCK_H
#define EVNET_SPINLOCK_H

typedef struct spinlock {
  int lock;
} spinlock_t;

static inline void spinlock_init(spinlock_t *lock) { lock->lock = 0; }

static inline void spinlock_lock(spinlock_t *lock) {
  while (__sync_lock_test_and_set(&lock->lock, 1)) {
  }
}

static inline int spinlock_trylock(spinlock_t *lock) {
  return __sync_lock_test_and_set(&lock->lock, 1) == 0;
}

static inline void spinlock_unlock(spinlock_t *lock) { __sync_lock_release(&lock->lock); }

static inline void spinlock_destroy(spinlock_t *lock) { (void)lock; }

#endif
