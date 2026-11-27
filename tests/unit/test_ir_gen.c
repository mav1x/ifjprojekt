/**
 * Autor: Martin Mika (xmikama00)
 *
 * [AI] Pri vytvareni tohoto souboru byla vyuzita AI (Claude - Opus 5.5) - debugging, komentare, ruzna konzultace k reseni problemu.
 */
#include "ir_gen.h"
#include "error.h"
#include "optimizer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
static int checks = 0;

static char *dump_to_str(const IrProgram *prog) {
  FILE *f = tmpfile();
  if (f == NULL) {
    return NULL;
  }
  ir_dump(prog, f);
  long n = ftell(f);
  rewind(f);
  char *s = (char *)calloc((size_t)n + 1, 1);
  if (s != NULL && fread(s, 1, (size_t)n, f) != (size_t)n) {
    free(s);
    s = NULL;
  }
  fclose(f);
  return s;
}

static void check_prog(const char *what, IrProgram *prog,
                       const char *expected) {
  checks++;
  char *got = dump_to_str(prog);
  if (got == NULL || strcmp(got, expected) != 0) {
    failures++;
    fprintf(stderr, "FAIL %s\n-- ocekavano:\n%s-- dostali:\n%s", what,
            expected, got ? got : "(NULL)\n");
  }
  free(got);
}

static void check(const char *what, int cond) {
  checks++;
  if (!cond) {
    failures++;
    fprintf(stderr, "FAIL %s\n", what);
  }
}

/* Stavba stromu (uzly uvolnuje expr_tree_free z psa.c) */

static ExprNode *node(ExprNodeType t) {
  ExprNode *n = (ExprNode *)calloc(1, sizeof(ExprNode));
  n->type = t;
  return n;
}

static char *dup(const char *s) {
  char *p = (char *)malloc(strlen(s) + 1);
  strcpy(p, s);
  return p;
}

static ExprNode *n_int(int64_t v) {
  ExprNode *n = node(EXPR_INT);
  n->value.int_val = v;
  return n;
}

static ExprNode *n_dbl(double v) {
  ExprNode *n = node(EXPR_DOUBLE);
  n->value.double_val = v;
  return n;
}

static ExprNode *n_str(const char *s) {
  ExprNode *n = node(EXPR_STRING);
  n->value.str_val = dup(s);
  return n;
}

static ExprNode *n_id(const char *s) {
  ExprNode *n = node(EXPR_ID);
  n->value.str_val = dup(s);
  return n;
}

static ExprNode *n_bin(ExprNodeType t, ExprNode *l, ExprNode *r) {
  ExprNode *n = node(t);
  n->left = l;
  n->right = r;
  return n;
}

static ExprNode *n_call(const char *name, bool builtin, ExprNode *arg) {
  ExprNode *n = node(EXPR_CALL);
  n->value.str_val = dup(name);
  n->is_builtin = builtin;
  n->args = (ExprNode **)malloc(sizeof(ExprNode *));
  n->args[0] = arg;
  n->arg_count = 1;
  return n;
}

// Testovaci "tabulka symbolu": i* = Int, d* = Double, s* = String
static DataType lookup_type(const ExprNode *leaf) {
  switch (leaf->value.str_val[0]) {
  case 'i':
    return TYPE_INT;
  case 'd':
    return TYPE_DOUBLE;
  case 's':
    return TYPE_STRING;
  case 'f': // Dopredne volana funkce, typ zatim neznamy
    return TYPE_UNKNOWN;
  default:
    return TYPE_UNIT;
  }
}

static int lookup(void *ctx, const ExprNode *leaf, IrSym *out) {
  (void)ctx;
  IrOperand op = leaf->type == EXPR_ID ? ir_var(leaf->value.str_val)
                                       : ir_none();
  *out = (IrSym){op, lookup_type(leaf), NULL, 0};
  return 0;
}

// x = i / 2 + d  ->  IDIV, INT2FLOAT, ADD
static void test_arith(void) {
  IrProgram p;
  ir_init(&p);
  IrGen g = {&p, lookup, NULL};
  ExprNode *e =
      n_bin(EXPR_ADD, n_bin(EXPR_DIV, n_id("i"), n_int(2)), n_id("d"));
  IrOperand res;
  DataType t;
  check("arith ok", ir_gen_expr(&g, e, &res, &t) == ERR_OK);
  check("arith typ", t == TYPE_DOUBLE);
  ir_emit(&p, IR_MOVE, ir_var("x"), res, ir_none());
  expr_tree_free(e);
  check_prog("arith", &p,
             "  IDIV %t0, i, 2\n"
             "  INT2FLOAT %t1, %t0\n"
             "  ADD %t2, %t1, d\n"
             "  MOVE x, %t2\n");
  ir_optimize(&p, OPT_ALL);
  check_prog("arith opt", &p,
             "  IDIV %t0, i, 2\n"
             "  INT2FLOAT %t1, %t0\n"
             "  ADD x, %t1, d\n");
  ir_free(&p);
}

// Konstantni vyraz 1 + 2.5 * 2 se cely slozi (konverze uz pri generovani)
static void test_const_expr(void) {
  IrProgram p;
  ir_init(&p);
  IrGen g = {&p, lookup, NULL};
  ExprNode *e = n_bin(EXPR_ADD, n_int(1),
                      n_bin(EXPR_MUL, n_dbl(2.5), n_int(2)));
  IrOperand res;
  DataType t;
  ir_gen_expr(&g, e, &res, &t);
  ir_emit(&p, IR_MOVE, ir_var("x"), res, ir_none());
  expr_tree_free(e);
  ir_optimize(&p, OPT_ALL);
  check_prog("konstanty", &p, "  MOVE x, 6\n");
  ir_free(&p);
}

// print("a" + s)
static void test_call(void) {
  IrProgram p;
  ir_init(&p);
  IrGen g = {&p, lookup, NULL};
  ExprNode *e =
      n_call("print", true, n_bin(EXPR_ADD, n_str("a"), n_id("s")));
  IrOperand res;
  DataType t;
  check("call ok", ir_gen_expr(&g, e, &res, &t) == ERR_OK);
  check("call typ", t == TYPE_UNIT);
  expr_tree_free(e);
  ir_optimize(&p, OPT_ALL);
  check_prog("call", &p,
             "  CONCAT %t0, \"a\", s\n"
             "  PARAM %t0, 2\n" // Druhy operand = typ argumentu (String)
             "  CALL_BUILTIN 0, 1\n");
  ir_free(&p);
}

// while i <= 10 / if s != "x"
static void test_cond(void) {
  IrProgram p;
  ir_init(&p);
  IrGen g = {&p, lookup, NULL};
  IrOperand l = ir_new_label(&p);
  ExprNode *c1 = n_bin(EXPR_LTE, n_id("i"), n_int(10));
  ExprNode *c2 = n_bin(EXPR_NEQ, n_id("s"), n_str("x"));
  check("cond1", ir_gen_cond(&g, c1, l) == ERR_OK);
  check("cond2", ir_gen_cond(&g, c2, l) == ERR_OK);
  expr_tree_free(c1);
  expr_tree_free(c2);
  check_prog("cond", &p,
             "  GT %t0, i, 10\n"
             "  JUMPIFEQ L0, %t0, true\n"
             "  JUMPIFEQ L0, s, \"x\"\n");
  ir_free(&p);
}

// "a" * 2 je typova chyba
static void test_type_error(void) {
  IrProgram p;
  ir_init(&p);
  IrGen g = {&p, lookup, NULL};
  ExprNode *e = n_bin(EXPR_MUL, n_str("a"), n_int(2));
  IrOperand res;
  DataType t;
  check("typova chyba", ir_gen_expr(&g, e, &res, &t) == ERR_SEM_TYPE);
  expr_tree_free(e);
  ir_free(&p);
}

// PSA uklada unarni minus jako 0 - x: -5 se slozi, -d je Double
static void test_unary_minus(void) {
  IrProgram p;
  ir_init(&p);
  IrGen g = {&p, lookup, NULL};
  ExprNode *e1 = n_bin(EXPR_SUB, n_int(0), n_int(5));
  ExprNode *e2 = n_bin(EXPR_SUB, n_int(0), n_id("d"));
  IrOperand r1, r2;
  DataType t1, t2;
  ir_gen_expr(&g, e1, &r1, &t1);
  ir_emit(&p, IR_MOVE, ir_var("a"), r1, ir_none());
  ir_gen_expr(&g, e2, &r2, &t2);
  ir_emit(&p, IR_MOVE, ir_var("b"), r2, ir_none());
  check("minus typy", t1 == TYPE_INT && t2 == TYPE_DOUBLE);
  expr_tree_free(e1);
  expr_tree_free(e2);
  ir_optimize(&p, OPT_ALL);
  check_prog("minus", &p, "  MOVE a, -5\n  SUB b, 0, d\n");
  ir_free(&p);
}

// i + f(1), kde f ma zatim neznamy typ -> bere se Int z leve strany
static void test_unknown_type(void) {
  IrProgram p;
  ir_init(&p);
  IrGen g = {&p, lookup, NULL};
  ExprNode *e = n_bin(EXPR_ADD, n_id("i"), n_call("f", false, n_int(1)));
  IrOperand res;
  DataType t;
  check("unknown ok", ir_gen_expr(&g, e, &res, &t) == ERR_OK);
  check("unknown typ", t == TYPE_INT);
  expr_tree_free(e);
  ir_free(&p);
}

int main(void) {
  test_unary_minus();
  test_unknown_type();
  test_arith();
  test_const_expr();
  test_call();
  test_cond();
  test_type_error();
  printf("test_ir_gen: %d/%d OK\n", checks - failures, checks);
  return failures == 0 ? 0 : 1;
}
