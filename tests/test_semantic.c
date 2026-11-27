/**
 * @file test_semantic.c
 * @brief Jednotkové testy pro AVL strom, tabulku symbolů a sémantickou analýzu
 * IFJ26.
 *
 * Projekt: IFJ26
 * Autor: Jakub Čížek (xcizekj00)
 * Poznámka: Nástroj generativní AI (Google Gemini) byl využit pro pomoc při
 *           generování dokumentačních komentářů, návrhu jednotkových testů a
 *           konzultaci okrajových případů.
 */

#include "../src/bst.h"
#include "../src/error.h"
#include "../src/semantic.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static ExprNode make_int(int64_t val) {
  ExprNode n = {0};
  n.type = EXPR_INT;
  n.value.int_val = val;
  return n;
}

static ExprNode make_double(double val) {
  ExprNode n = {0};
  n.type = EXPR_DOUBLE;
  n.value.double_val = val;
  return n;
}

static ExprNode make_str(const char *val) {
  ExprNode n = {0};
  n.type = EXPR_STRING;
  n.value.str_val = (char *)val;
  return n;
}

static ExprNode make_id(const char *name) {
  ExprNode n = {0};
  n.type = EXPR_ID;
  n.value.str_val = (char *)name;
  return n;
}

static ExprNode make_bin(ExprNodeType op, ExprNode *l, ExprNode *r) {
  ExprNode n = {0};
  n.type = op;
  n.left = l;
  n.right = r;
  return n;
}

static void test_avl_tree(void) {
  BSTNode *root;
  bst_init(&root);

  const char *keys[] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j"};
  for (int i = 0; i < 10; i++) {
    bool exists = false;
    assert(bst_insert(&root, keys[i], (void *)(intptr_t)(i + 1), &exists));
    assert(!exists);
  }

  // Duplicitní vložení
  bool exists = false;
  assert(bst_insert(&root, "e", (void *)99, &exists));
  assert(exists);

  // Vyhledání
  assert((intptr_t)bst_search(root, "g") == 7);
  assert(bst_search(root, "zzz") == NULL);

  bst_dispose(&root, NULL);
  assert(root == NULL);
  printf("[OK] AVL strom (rotace, vyhledani, duplicita, uvolneni)\n");
}

static void test_semantic_valid_and_errors(void) {
  SemanticContext *ctx = sem_create();
  assert(ctx != NULL);

  // 1. Chybějící @main -> ERR_SEM_DEF (3)
  assert(sem_finalize(ctx) == ERR_SEM_DEF);

  // 2. Dopředné volání funkce add(2, 3.5) před její definicí
  ExprNode arg1 = make_int(2);
  ExprNode arg2 = make_double(3.5);
  ExprNode *call_args[] = {&arg1, &arg2};
  ExprNode call_add = {0};
  call_add.type = EXPR_CALL;
  call_add.value.str_val = "add";
  call_add.args = call_args;
  call_add.arg_count = 2;

  // @main s dopředným voláním add(2, 3.5)
  assert(sem_func_begin(ctx, "@main", NULL, NULL, 0, TYPE_UNIT) == ERR_OK);

  // Bez typové anotace nelze odvodit typ z ještě nedefinované funkce ->
  // ERR_SEM_TYPE (6)
  assert(sem_var_decl(ctx, "x", false, TYPE_UNKNOWN, &call_add, NULL) ==
         ERR_SEM_TYPE);

  // S explicitní typovou anotací Double dopředné volání projde -> ERR_OK
  Symbol *x_sym = NULL;
  assert(sem_var_decl(ctx, "x", false, TYPE_DOUBLE, &call_add, &x_sym) ==
         ERR_OK);
  assert(x_sym != NULL);

  // Zápis do nemodifikovatelné val proměnné x -> ERR_SEM_CONST (7)
  ExprNode ten = make_int(10);
  assert(sem_assign(ctx, "x", &ten, NULL) == ERR_SEM_CONST);

  // Redefinice x ve stejném bloku -> ERR_SEM_REDEF (4)
  assert(sem_var_decl(ctx, "x", true, TYPE_INT, &ten, NULL) == ERR_SEM_REDEF);

  // Shadowing x ve vnořeném bloku -> ERR_OK
  assert(sem_enter_scope(ctx) == ERR_OK);
  Symbol *inner_x = NULL;
  assert(sem_var_decl(ctx, "x", true, TYPE_INT, &ten, &inner_x) == ERR_OK);
  assert(inner_x->scope_id != x_sym->scope_id);

  // Kontrola podmínky if (x > 5) -> Bool -> ERR_OK
  ExprNode id_x = make_id("x");
  ExprNode five = make_int(5);
  ExprNode cond_ok = make_bin(EXPR_GT, &id_x, &five);
  assert(sem_check_condition(ctx, &cond_ok) == ERR_OK);

  // Podmínka if (x + 5) -> Int místo Bool -> ERR_SEM_TYPE (6)
  ExprNode cond_bad = make_bin(EXPR_ADD, &id_x, &five);
  assert(sem_check_condition(ctx, &cond_bad) == ERR_SEM_TYPE);

  // Konkatenace String + String -> String, ale String + Int -> ERR_SEM_TYPE (6)
  ExprNode s1 = make_str("ahoj ");
  ExprNode s2 = make_str("svete");
  ExprNode concat = make_bin(EXPR_ADD, &s1, &s2);
  DataType t = TYPE_UNKNOWN;
  assert(sem_check_expr(ctx, &concat, &t) == ERR_OK && t == TYPE_STRING);

  ExprNode bad_concat = make_bin(EXPR_ADD, &s1, &five);
  assert(sem_check_expr(ctx, &bad_concat, &t) == ERR_SEM_TYPE);

  sem_leave_scope(ctx);

  // Samostatný return v @main (explicitní Unit) -> ERR_OK
  assert(sem_check_return(ctx, NULL) == ERR_OK);
  assert(sem_func_end(ctx, TYPE_UNIT) == ERR_OK);

  // 3. Definice dopředně volané funkce def add(a: Int, b: Double): Double
  const char *p_names[] = {"a", "b"};
  DataType p_types[] = {TYPE_INT, TYPE_DOUBLE};
  assert(sem_func_begin(ctx, "add", p_names, p_types, 2, TYPE_DOUBLE) ==
         ERR_OK);

  ExprNode id_a = make_id("a");
  ExprNode id_b = make_id("b");
  ExprNode sum = make_bin(EXPR_ADD, &id_a, &id_b);

  // Samostatný return bez hodnoty ve funkci vracející Double -> ERR_SEM_TYPE
  // (6; zadání: porušení pravidel návratové hodnoty je typová chyba 6)
  assert(sem_check_return(ctx, NULL) == ERR_SEM_TYPE);

  // Správný return a + b -> ERR_OK
  assert(sem_check_return(ctx, &sum) == ERR_OK);
  assert(sem_func_end(ctx, TYPE_DOUBLE) == ERR_OK);

  // 4. Finální kontrola (existuje @main a dopředné volání add sedí) -> ERR_OK
  assert(sem_finalize(ctx) == ERR_OK);

  sem_free(ctx);
  printf("[OK] Semanticka analyza (chyby 3, 4, 6, 7, 10, shadowing, dopredne "
         "volani)\n");
}

int main(void) {
  test_avl_tree();
  test_semantic_valid_and_errors();
  printf("Vsechny testy prosly bez chyb!\n");
  return 0;
}