/**
 * Autor: Martin Mika (xmikama00)
 *
 * [AI] Pri vytvareni tohoto souboru byla vyuzita AI (Claude - Opus 5.5) - debugging, komentare, ruzna konzultace k reseni problemu.
 */

#include "ir.h"
#include "optimizer.h"
#include "error.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
static int checks = 0;

// Vypise program do retezce (pres docasny soubor)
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

// x = 2 * 3 + 4  ->  MOVE x, 10
static void test_fold_chain(void) {
  IrProgram p;
  ir_init(&p);
  IrOperand t0 = ir_new_temp(&p), t1 = ir_new_temp(&p);
  ir_emit(&p, IR_MUL, t0, ir_int(2), ir_int(3));
  ir_emit(&p, IR_ADD, t1, t0, ir_int(4));
  ir_emit(&p, IR_MOVE, ir_var("x"), t1, ir_none());
  ir_optimize(&p, OPT_ALL);
  check_prog("skladani retezce", &p, "  MOVE x, 10\n");
  ir_free(&p);
}

// s = "a" + "b"; d = 1 (Int) prevedeno na Double; deleni nulou zustava
static void test_fold_types(void) {
  IrProgram p;
  ir_init(&p);
  IrOperand t0 = ir_new_temp(&p), t1 = ir_new_temp(&p),
            t2 = ir_new_temp(&p), t3 = ir_new_temp(&p);
  ir_emit(&p, IR_CONCAT, t0, ir_string("ab"), ir_string("cd"));
  ir_emit(&p, IR_MOVE, ir_var("s"), t0, ir_none());
  ir_emit(&p, IR_INT2FLOAT, t1, ir_int(1), ir_none());
  ir_emit(&p, IR_DIV, t2, ir_double(3.0), t1);
  ir_emit(&p, IR_MOVE, ir_var("d"), t2, ir_none());
  ir_emit(&p, IR_IDIV, t3, ir_var("a"), ir_int(0));
  ir_emit(&p, IR_MOVE, ir_var("e"), t3, ir_none());
  ir_optimize(&p, OPT_ALL);
  check_prog("typy", &p,
             "  MOVE s, \"abcd\"\n"
             "  MOVE d, 3\n"
             "  IDIV e, a, 0\n");
  ir_free(&p);
}

// x + 0 a x * 1 pro Int
static void test_algebra(void) {
  IrProgram p;
  ir_init(&p);
  IrOperand t0 = ir_new_temp(&p), t1 = ir_new_temp(&p);
  ir_emit(&p, IR_ADD, t0, ir_var("a"), ir_int(0));
  ir_emit(&p, IR_MUL, t1, ir_int(1), t0);
  ir_emit(&p, IR_MOVE, ir_var("y"), t1, ir_none());
  ir_optimize(&p, OPT_ALL);
  // a * 1 + 0 -> MOVE t, a -> slouceni s naslednym MOVE
  check_prog("algebra", &p, "  MOVE y, a\n");
  ir_free(&p);
}

// if 1 < 2 then A else B  ->  jen A
static void test_const_branch(void) {
  IrProgram p;
  ir_init(&p);
  IrOperand l_else = ir_new_label(&p), l_end = ir_new_label(&p);
  IrOperand t0 = ir_new_temp(&p);
  ir_emit(&p, IR_LT, t0, ir_int(1), ir_int(2));
  ir_emit(&p, IR_JUMPIFEQ, l_else, t0, ir_bool(false));
  ir_emit(&p, IR_MOVE, ir_var("x"), ir_string("A"), ir_none());
  ir_emit(&p, IR_JUMP, ir_none(), l_end, ir_none());
  ir_emit(&p, IR_LABEL, ir_none(), l_else, ir_none());
  ir_emit(&p, IR_MOVE, ir_var("x"), ir_string("B"), ir_none());
  ir_emit(&p, IR_LABEL, ir_none(), l_end, ir_none());
  ir_optimize(&p, OPT_ALL);
  check_prog("konstantni vetveni", &p, "  MOVE x, \"A\"\n");
  ir_free(&p);
}

// Vysledek volani se nepouzije -> volani zustane, vysledek se zahodi
static void test_call_kept(void) {
  IrProgram p;
  ir_init(&p);
  IrOperand t0 = ir_new_temp(&p);
  ir_emit(&p, IR_FUNC_BEGIN, ir_none(), ir_func("main"), ir_none());
  ir_emit(&p, IR_PARAM, ir_none(), ir_string("hi"), ir_none());
  ir_emit(&p, IR_CALL, t0, ir_func("f"), ir_int(1));
  ir_emit(&p, IR_RETURN, ir_none(), ir_none(), ir_none());
  ir_emit(&p, IR_MOVE, ir_var("dead"), ir_int(1), ir_none());
  ir_emit(&p, IR_FUNC_END, ir_none(), ir_none(), ir_none());
  ir_optimize(&p, OPT_ALL);
  check_prog("volani", &p,
             "FUNC_BEGIN @main\n"
             "  PARAM \"hi\"\n"
             "  CALL @f, 1\n"
             "  RETURN\n"
             "  FUNC_END\n");
  ir_free(&p);
}

// Cyklus s promennou podminkou se nesmi rozbit
static void test_loop_kept(void) {
  IrProgram p;
  ir_init(&p);
  IrOperand l_start = ir_new_label(&p), l_end = ir_new_label(&p);
  IrOperand t0 = ir_new_temp(&p), t1 = ir_new_temp(&p);
  ir_emit(&p, IR_LABEL, ir_none(), l_start, ir_none());
  ir_emit(&p, IR_LT, t0, ir_var("i"), ir_int(10));
  ir_emit(&p, IR_JUMPIFEQ, l_end, t0, ir_bool(false));
  ir_emit(&p, IR_ADD, t1, ir_var("i"), ir_int(1));
  ir_emit(&p, IR_MOVE, ir_var("i"), t1, ir_none());
  ir_emit(&p, IR_JUMP, ir_none(), l_start, ir_none());
  ir_emit(&p, IR_LABEL, ir_none(), l_end, ir_none());
  ir_optimize(&p, OPT_ALL);
  check_prog("cyklus", &p,
             "LABEL L0\n"
             "  LT %t0, i, 10\n"
             "  JUMPIFEQ L1, %t0, false\n"
             "  ADD i, i, 1\n"
             "  JUMP L0\n"
             "LABEL L1\n");
  ir_free(&p);
}

int main(void) {
  test_fold_chain();
  test_fold_types();
  test_algebra();
  test_const_branch();
  test_call_kept();
  test_loop_kept();
  printf("test_optimizer: %d/%d OK\n", checks - failures, checks);
  return failures == 0 ? 0 : 1;
}
