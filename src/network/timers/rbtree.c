/*
 * Copyright (C) Igor Sysoev
 * Copyright (C) Nginx, Inc.
 */

#include "rbtree.h"

/*
 * 红黑树实现依据 Cormen、Leiserson 与 Rivest 的《Introduction to Algorithms》
 * 中给出的算法。
 */

static inline void ngx_rbtree_left_rotate(ngx_rbtree_node_t **root, ngx_rbtree_node_t *sentinel,
                                          ngx_rbtree_node_t *node);
static inline void ngx_rbtree_right_rotate(ngx_rbtree_node_t **root, ngx_rbtree_node_t *sentinel,
                                           ngx_rbtree_node_t *node);

void ngx_rbtree_insert(ngx_rbtree_t *tree, ngx_rbtree_node_t *node) {
  ngx_rbtree_node_t **root, *temp, *sentinel;

  /* 二叉查找树插入 */

  root = &tree->root;
  sentinel = tree->sentinel;

  if (*root == sentinel) { // 空树
    node->parent = NULL;
    node->left = sentinel;
    node->right = sentinel;
    ngx_rbt_black(node);
    *root = node;

    return;
  }

  // 插入位置比较规则由调用方指定
  tree->insert(*root, node, sentinel);

  /* 重新平衡 */

  while (node != *root && ngx_rbt_is_red(node->parent)) {

    if (node->parent == node->parent->parent->left) {
      temp = node->parent->parent->right;

      if (ngx_rbt_is_red(temp)) {
        ngx_rbt_black(node->parent);
        ngx_rbt_black(temp);
        ngx_rbt_red(node->parent->parent);
        node = node->parent->parent;

      } else {
        if (node == node->parent->right) {
          node = node->parent;
          ngx_rbtree_left_rotate(root, sentinel, node);
        }

        ngx_rbt_black(node->parent);
        ngx_rbt_red(node->parent->parent);
        ngx_rbtree_right_rotate(root, sentinel, node->parent->parent);
      }

    } else {
      temp = node->parent->parent->left;

      if (ngx_rbt_is_red(temp)) {
        ngx_rbt_black(node->parent);
        ngx_rbt_black(temp);
        ngx_rbt_red(node->parent->parent);
        node = node->parent->parent;

      } else {
        if (node == node->parent->left) {
          node = node->parent;
          ngx_rbtree_right_rotate(root, sentinel, node);
        }

        ngx_rbt_black(node->parent);
        ngx_rbt_red(node->parent->parent);
        ngx_rbtree_left_rotate(root, sentinel, node->parent->parent);
      }
    }
  }

  ngx_rbt_black(*root);
}

void ngx_rbtree_insert_value(ngx_rbtree_node_t *temp, ngx_rbtree_node_t *node,
                             ngx_rbtree_node_t *sentinel) {
  ngx_rbtree_node_t **p;

  for (;;) {

    p = (node->key < temp->key) ? &temp->left : &temp->right;

    if (*p == sentinel) {
      break;
    }

    temp = *p;
  }

  *p = node;
  node->parent = temp;
  node->left = sentinel;
  node->right = sentinel;
  ngx_rbt_red(node);
}

void ngx_rbtree_insert_timer_value(ngx_rbtree_node_t *temp, ngx_rbtree_node_t *node,
                                   ngx_rbtree_node_t *sentinel) {
  ngx_rbtree_node_t **p;

  for (;;) {

    /*
     * 定时器的键值范围较小，通常只跨越几分钟；
     * 以 32 位毫秒存储时每 49 天回绕一次，比较时需考虑回绕。
     */

    /* node->key < temp->key */
    p = ((ngx_rbtree_key_int_t)(node->key - temp->key) < 0) ? &temp->left : &temp->right;

    if (*p == sentinel) {
      break;
    }

    temp = *p;
  }

  *p = node;
  node->parent = temp;
  node->left = sentinel;
  node->right = sentinel;
  ngx_rbt_red(node);
}

void ngx_rbtree_delete(ngx_rbtree_t *tree, ngx_rbtree_node_t *node) {
  ngx_uint_t red;
  ngx_rbtree_node_t **root, *sentinel, *subst, *temp, *w;

  /* 二叉查找树删除 */

  root = &tree->root;
  sentinel = tree->sentinel;

  if (node->left == sentinel) {
    temp = node->right;
    subst = node;

  } else if (node->right == sentinel) {
    temp = node->left;
    subst = node;

  } else {
    subst = ngx_rbtree_min(node->right, sentinel);

    if (subst->left != sentinel) {
      temp = subst->left;
    } else {
      temp = subst->right;
    }
  }

  if (subst == *root) {
    *root = temp;
    ngx_rbt_black(temp);

    /* 清理被删除节点的字段 */
    node->left = NULL;
    node->right = NULL;
    node->parent = NULL;
    node->key = 0;

    return;
  }

  red = ngx_rbt_is_red(subst);

  if (subst == subst->parent->left) {
    subst->parent->left = temp;

  } else {
    subst->parent->right = temp;
  }

  if (subst == node) {

    temp->parent = subst->parent;

  } else {

    if (subst->parent == node) {
      temp->parent = subst;

    } else {
      temp->parent = subst->parent;
    }

    subst->left = node->left;
    subst->right = node->right;
    subst->parent = node->parent;
    ngx_rbt_copy_color(subst, node);

    if (node == *root) {
      *root = subst;

    } else {
      if (node == node->parent->left) {
        node->parent->left = subst;
      } else {
        node->parent->right = subst;
      }
    }

    if (subst->left != sentinel) {
      subst->left->parent = subst;
    }

    if (subst->right != sentinel) {
      subst->right->parent = subst;
    }
  }

  /* 清理被删除节点的字段 */
  node->left = NULL;
  node->right = NULL;
  node->parent = NULL;
  node->key = 0;

  if (red) {
    return;
  }

  /* 删除后修复颜色 */

  while (temp != *root && ngx_rbt_is_black(temp)) {

    if (temp == temp->parent->left) {
      w = temp->parent->right;

      if (ngx_rbt_is_red(w)) {
        ngx_rbt_black(w);
        ngx_rbt_red(temp->parent);
        ngx_rbtree_left_rotate(root, sentinel, temp->parent);
        w = temp->parent->right;
      }

      if (ngx_rbt_is_black(w->left) && ngx_rbt_is_black(w->right)) {
        ngx_rbt_red(w);
        temp = temp->parent;

      } else {
        if (ngx_rbt_is_black(w->right)) {
          ngx_rbt_black(w->left);
          ngx_rbt_red(w);
          ngx_rbtree_right_rotate(root, sentinel, w);
          w = temp->parent->right;
        }

        ngx_rbt_copy_color(w, temp->parent);
        ngx_rbt_black(temp->parent);
        ngx_rbt_black(w->right);
        ngx_rbtree_left_rotate(root, sentinel, temp->parent);
        temp = *root;
      }

    } else {
      w = temp->parent->left;

      if (ngx_rbt_is_red(w)) {
        ngx_rbt_black(w);
        ngx_rbt_red(temp->parent);
        ngx_rbtree_right_rotate(root, sentinel, temp->parent);
        w = temp->parent->left;
      }

      if (ngx_rbt_is_black(w->left) && ngx_rbt_is_black(w->right)) {
        ngx_rbt_red(w);
        temp = temp->parent;

      } else {
        if (ngx_rbt_is_black(w->left)) {
          ngx_rbt_black(w->right);
          ngx_rbt_red(w);
          ngx_rbtree_left_rotate(root, sentinel, w);
          w = temp->parent->left;
        }

        ngx_rbt_copy_color(w, temp->parent);
        ngx_rbt_black(temp->parent);
        ngx_rbt_black(w->left);
        ngx_rbtree_right_rotate(root, sentinel, temp->parent);
        temp = *root;
      }
    }
  }

  ngx_rbt_black(temp);
}

static inline void ngx_rbtree_left_rotate(ngx_rbtree_node_t **root, ngx_rbtree_node_t *sentinel,
                                          ngx_rbtree_node_t *node) {
  ngx_rbtree_node_t *temp;

  temp = node->right;
  node->right = temp->left;

  if (temp->left != sentinel) {
    temp->left->parent = node;
  }

  temp->parent = node->parent;

  if (node == *root) {
    *root = temp;

  } else if (node == node->parent->left) {
    node->parent->left = temp;

  } else {
    node->parent->right = temp;
  }

  temp->left = node;
  node->parent = temp;
}

static inline void ngx_rbtree_right_rotate(ngx_rbtree_node_t **root, ngx_rbtree_node_t *sentinel,
                                           ngx_rbtree_node_t *node) {
  ngx_rbtree_node_t *temp;

  temp = node->left;
  node->left = temp->right;

  if (temp->right != sentinel) {
    temp->right->parent = node;
  }

  temp->parent = node->parent;

  if (node == *root) {
    *root = temp;

  } else if (node == node->parent->right) {
    node->parent->right = temp;

  } else {
    node->parent->left = temp;
  }

  temp->right = node;
  node->parent = temp;
}

ngx_rbtree_node_t *ngx_rbtree_next(ngx_rbtree_t *tree, ngx_rbtree_node_t *node) {
  ngx_rbtree_node_t *root, *sentinel, *parent;

  sentinel = tree->sentinel;

  if (node->right != sentinel) {
    return ngx_rbtree_min(node->right, sentinel);
  }

  root = tree->root;

  for (;;) {
    parent = node->parent;

    if (node == root) {
      return NULL;
    }

    if (node == parent->left) {
      return parent;
    }

    node = parent;
  }
}
