/**
 * @file bst.c
 * @brief Implementace výškově vyváženého binárního vyhledávacího stromu (AVL).
 *
 * Projekt: IFJ26
 * Autor: Jakub Čížek (xcizekj00)
 * Poznámka: Nástroj generativní AI (Google Gemini) byl využit pro pomoc při
 *           generování dokumentačních komentářů, návrhu jednotkových testů a
 *           konzultaci okrajových případů.
 */

#include "bst.h"
#include <stdlib.h>
#include <string.h>

static int max_int(int a, int b) { return (a > b) ? a : b; }

static int node_height(BSTNode *node) {
  return (node != NULL) ? node->height : 0;
}

static int get_balance(BSTNode *node) {
  if (node == NULL) {
    return 0;
  }
  return node_height(node->left) - node_height(node->right);
}

static char *copy_key(const char *src) {
  size_t len = strlen(src) + 1;
  char *dst = (char *)malloc(len);
  if (dst != NULL) {
    memcpy(dst, src, len);
  }
  return dst;
}

static BSTNode *create_node(const char *key, void *data) {
  BSTNode *node = (BSTNode *)malloc(sizeof(BSTNode));
  if (node == NULL) {
    return NULL;
  }

  node->key = copy_key(key);
  if (node->key == NULL) {
    free(node);
    return NULL;
  }

  node->data = data;
  node->height = 1;
  node->left = NULL;
  node->right = NULL;
  return node;
}

static BSTNode *rotate_right(BSTNode *y) {
  BSTNode *x = y->left;
  BSTNode *t2 = x->right;

  x->right = y;
  y->left = t2;

  y->height = 1 + max_int(node_height(y->left), node_height(y->right));
  x->height = 1 + max_int(node_height(x->left), node_height(x->right));

  return x;
}

static BSTNode *rotate_left(BSTNode *x) {
  BSTNode *y = x->right;
  BSTNode *t2 = y->left;

  y->left = x;
  x->right = t2;

  x->height = 1 + max_int(node_height(x->left), node_height(x->right));
  y->height = 1 + max_int(node_height(y->left), node_height(y->right));

  return y;
}

static BSTNode *insert_recursive(BSTNode *node, const char *key, void *data,
                                 bool *already_exists, bool *alloc_ok) {
  if (node == NULL) {
    BSTNode *new_node = create_node(key, data);
    if (new_node == NULL) {
      *alloc_ok = false;
    }
    return new_node;
  }

  int cmp = strcmp(key, node->key);
  if (cmp < 0) {
    node->left =
        insert_recursive(node->left, key, data, already_exists, alloc_ok);
  } else if (cmp > 0) {
    node->right =
        insert_recursive(node->right, key, data, already_exists, alloc_ok);
  } else {
    *already_exists = true;
    return node;
  }

  if (!(*alloc_ok)) {
    return node;
  }

  node->height = 1 + max_int(node_height(node->left), node_height(node->right));
  int balance = get_balance(node);

  // Levý-Levý případ (LL)
  if (balance > 1 && strcmp(key, node->left->key) < 0) {
    return rotate_right(node);
  }

  // Pravý-Pravý případ (RR)
  if (balance < -1 && strcmp(key, node->right->key) > 0) {
    return rotate_left(node);
  }

  // Levý-Pravý případ (LR)
  if (balance > 1 && strcmp(key, node->left->key) > 0) {
    node->left = rotate_left(node->left);
    return rotate_right(node);
  }

  // Pravý-Levý případ (RL)
  if (balance < -1 && strcmp(key, node->right->key) < 0) {
    node->right = rotate_right(node->right);
    return rotate_left(node);
  }

  return node;
}

void bst_init(BSTNode **root) {
  if (root != NULL) {
    *root = NULL;
  }
}

void *bst_search(BSTNode *root, const char *key) {
  BSTNode *curr = root;
  while (curr != NULL) {
    int cmp = strcmp(key, curr->key);
    if (cmp == 0) {
      return curr->data;
    } else if (cmp < 0) {
      curr = curr->left;
    } else {
      curr = curr->right;
    }
  }
  return NULL;
}

bool bst_insert(BSTNode **root, const char *key, void *data,
                bool *already_exists) {
  if (root == NULL || key == NULL) {
    return false;
  }

  bool exists = false;
  bool alloc_ok = true;

  *root = insert_recursive(*root, key, data, &exists, &alloc_ok);

  if (already_exists != NULL) {
    *already_exists = exists;
  }

  return alloc_ok;
}

void bst_dispose(BSTNode **root, void (*free_data)(void *)) {
  if (root == NULL || *root == NULL) {
    return;
  }

  bst_dispose(&((*root)->left), free_data);
  bst_dispose(&((*root)->right), free_data);

  if (free_data != NULL && (*root)->data != NULL) {
    free_data((*root)->data);
  }

  free((*root)->key);
  free(*root);
  *root = NULL;
}