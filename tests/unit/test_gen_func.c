/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 * Poznamka: Testy byly generovane pomoci AI.
 */

#include "emit.h"
#include "error.h"
#include "gen_func.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
static int checks = 0;

static void check(const char *what, int cond) {
  checks++;
  if (!cond) {
    failures++;
    fprintf(stderr, "FAIL %s\n", what);
  }
}

// Rucne sestavene uzly AST (bez parseru)
#define INT(v) (&(ExprNode){.type = EXPR_INT, .value.int_val = (v)})
#define DBL(v) (&(ExprNode){.type = EXPR_DOUBLE, .value.double_val = (v)})
#define STR(v) (&(ExprNode){.type = EXPR_STRING, .value.str_val = (char *)(v)})
#define UNIT() (&(ExprNode){.type = EXPR_UNIT})
#define ID(v) (&(ExprNode){.type = EXPR_ID, .value.str_val = (char *)(v)})
#define BIN(t, l, r) (&(ExprNode){.type = (t), .left = (l), .right = (r)})
#define ADD(l, r) BIN(EXPR_ADD, l, r)
#define SUB(l, r) BIN(EXPR_SUB, l, r)
#define MUL(l, r) BIN(EXPR_MUL, l, r)
#define DIV(l, r) BIN(EXPR_DIV, l, r)
#define NEG(v) SUB(INT(0), v)
#define ARGS(...) (ExprNode *[]){__VA_ARGS__}
#define NARGS(...) (sizeof(ARGS(__VA_ARGS__)) / sizeof(ExprNode *))
#define CALL(name, ...)                                                        \
  (&(ExprNode){.type = EXPR_CALL,                                              \
               .value.str_val = (char *)(name),                                \
               .args = ARGS(__VA_ARGS__),                                      \
               .arg_count = NARGS(__VA_ARGS__)})
#define CALL0(name) (&(ExprNode){.type = EXPR_CALL, .value.str_val = (char *)(name)})

#define U TYPE_UNKNOWN
#define STMTS(...)                                                             \
  ((Block){.items = (Stmt *[]){__VA_ARGS__},                                   \
           .count = sizeof((Stmt *[]){__VA_ARGS__}) / sizeof(Stmt *)})
#define S_VAR(n, t, e)                                                         \
  (&(Stmt){.type = STMT_VAR,                                                   \
           .name = (char *)(n),                                                \
           .is_mutable = true,                                                 \
           .decl_type = (t),                                                   \
           .expr = (e)})
#define S_VAL(n, t, e)                                                         \
  (&(Stmt){.type = STMT_VAR, .name = (char *)(n), .decl_type = (t), .expr = (e)})
#define S_SET(n, e) (&(Stmt){.type = STMT_ASSIGN, .name = (char *)(n), .expr = (e)})
#define S_EXPR(e) (&(Stmt){.type = STMT_EXPR, .expr = (e)})
#define S_IF(c, t, f)                                                          \
  (&(Stmt){.type = STMT_IF, .expr = (c), .then_block = t, .else_block = f})
#define S_WHILE(c, b) (&(Stmt){.type = STMT_WHILE, .expr = (c), .then_block = b})
#define S_RET(e) (&(Stmt){.type = STMT_RETURN, .expr = (e)})
#define PRINT(e) S_EXPR(CALL("print", e))
#define ELSE_UNIT STMTS(S_EXPR(UNIT()))

#define FUNC(nm, main, rt, names, types, n, b)                                 \
  (&(FuncDef){.name = (char *)(nm),                                            \
              .is_main = (main),                                               \
              .param_names = (names),                                          \
              .param_types = (types),                                          \
              .param_count = (n),                                              \
              .ret_type = (rt),                                                \
              .body = b})
#define NAMES(...) ((char *[]){__VA_ARGS__})
#define TYPES(...) ((DataType[]){__VA_ARGS__})
#define FN0(nm, rt, b) FUNC(nm, false, rt, NULL, NULL, 0, b)
#define FN1(nm, rt, p, pt, b) FUNC(nm, false, rt, NAMES(p), TYPES(pt), 1, b)
#define MAIN(b) FUNC("run", true, TYPE_UNIT, NULL, NULL, 0, b)
#define PROGRAM(...)                                                           \
  ((Program){.funcs = (FuncDef *[]){__VA_ARGS__},                              \
             .count = sizeof((FuncDef *[]){__VA_ARGS__}) / sizeof(FuncDef *)})
#define SEP PRINT(STR("|"))

// Programy

// def factorial(n: Int): Int (cyklus) a fact(n: Int): Int (rekurze)
static int build_factorial(void) {
  Program p = PROGRAM(
      FN1("factorial", TYPE_INT, "n", TYPE_INT,
          STMTS(S_VAR("result", U, INT(1)), S_VAR("i", TYPE_INT, ID("n")),
                S_WHILE(BIN(EXPR_GT, ID("i"), INT(1)),
                        STMTS(S_SET("result", MUL(ID("result"), ID("i"))),
                              S_SET("i", SUB(ID("i"), INT(1))))),
                S_EXPR(ID("result")))),
      FN1("fact", TYPE_INT, "n", TYPE_INT,
          STMTS(S_IF(BIN(EXPR_LT, ID("n"), INT(2)), STMTS(S_EXPR(INT(1))),
                     STMTS(S_VAL("m", U, SUB(ID("n"), INT(1))),
                           S_VAL("f", U, CALL("fact", ID("m"))),
                           S_EXPR(MUL(ID("n"), ID("f"))))))),
      MAIN(STMTS(S_VAL("r", U, CALL("factorial", INT(5))), PRINT(ID("r")),
                 SEP, S_VAL("q", U, CALL("fact", INT(6))), PRINT(ID("q")))));
  return gen_program(&p);
}

// Vzajemna rekurze; main je definovana pred volanymi funkcemi
static int build_mutual(void) {
  Program p = PROGRAM(
      MAIN(STMTS(S_VAL("a", U, CALL("isEven", INT(10))), PRINT(ID("a")),
                 S_VAL("b", U, CALL("isOdd", INT(7))), PRINT(ID("b")),
                 S_VAL("c", U, CALL("isEven", INT(7))), PRINT(ID("c")))),
      FN1("isEven", TYPE_INT, "n", TYPE_INT,
          STMTS(S_IF(BIN(EXPR_EQ, ID("n"), INT(0)), STMTS(S_EXPR(INT(1))),
                     STMTS(S_VAL("m", U, SUB(ID("n"), INT(1))),
                           S_EXPR(CALL("isOdd", ID("m"))))))),
      FN1("isOdd", TYPE_INT, "n", TYPE_INT,
          STMTS(S_IF(BIN(EXPR_EQ, ID("n"), INT(0)), STMTS(S_EXPR(INT(0))),
                     STMTS(S_VAL("m", U, SUB(ID("n"), INT(1))),
                           S_EXPR(CALL("isEven", ID("m"))))))));
  return gen_program(&p);
}

// Konverze Int -> Double u argumentu a navratove hodnoty
static int build_convert(void) {
  Program p = PROGRAM(
      FN1("half", TYPE_DOUBLE, "x", TYPE_DOUBLE,
          STMTS(S_EXPR(DIV(ID("x"), INT(2))))),
      FN0("five", TYPE_DOUBLE, STMTS(S_EXPR(INT(5)))),
      FN0("four", TYPE_INT, STMTS(S_EXPR(INT(4)))),
      MAIN(STMTS(S_VAL("h", U, CALL("half", INT(3))),
                 S_VAL("hs", U, CALL("toStr", ID("h"))), PRINT(ID("hs")), SEP,
                 S_VAL("f", U, CALL0("five")),
                 S_VAL("fs", U, CALL("toStr", ID("f"))), PRINT(ID("fs")), SEP,
                 S_VAL("d", TYPE_DOUBLE, CALL0("four")),
                 S_VAL("ds", U, CALL("toStr", ID("d"))), PRINT(ID("ds")))));
  return gen_program(&p);
}

// Funkce typu Unit a samostatny return
static int build_unit(void) {
  Program p = PROGRAM(
      FN1("greet", TYPE_UNIT, "name", TYPE_STRING,
          STMTS(PRINT(STR("Hi ")), PRINT(ID("name")))),
      FN1("early", TYPE_UNIT, "n", TYPE_INT,
          STMTS(S_IF(BIN(EXPR_GT, ID("n"), INT(0)), STMTS(S_RET(NULL)),
                     ELSE_UNIT),
                PRINT(STR("neg")))),
      MAIN(STMTS(S_VAL("r", U, CALL("greet", STR("Bob"))), PRINT(ID("r")),
                 S_EXPR(CALL("early", INT(1))),
                 S_EXPR(CALL("early", NEG(INT(1)))))));
  return gen_program(&p);
}

// return z cyklu
static int build_return(void) {
  Program p = PROGRAM(
      FUNC("find", false, TYPE_INT, NAMES("s", "c"),
           TYPES(TYPE_STRING, TYPE_INT), 2,
           STMTS(S_VAR("i", U, INT(0)), S_VAL("n", U, CALL("strLength", ID("s"))),
                 S_WHILE(BIN(EXPR_LT, ID("i"), ID("n")),
                         STMTS(S_VAL("o", U, CALL("ord", ID("s"), ID("i"))),
                               S_IF(BIN(EXPR_EQ, ID("o"), ID("c")),
                                    STMTS(S_RET(ID("i"))), ELSE_UNIT),
                               S_SET("i", ADD(ID("i"), INT(1))))),
                 S_EXPR(NEG(INT(1))))),
      MAIN(STMTS(S_VAL("a", U, CALL("find", STR("hello"), INT(108))),
                 PRINT(ID("a")), SEP,
                 S_VAL("b", U, CALL("find", STR("abc"), INT(122))),
                 PRINT(ID("b")))));
  return gen_program(&p);
}

// Hluboka rekurze: lokalni promenne kazdeho volani se nesmi prepsat
static int build_deep(void) {
  Program p = PROGRAM(
      FN1("sum", TYPE_INT, "n", TYPE_INT,
          STMTS(S_IF(BIN(EXPR_EQ, ID("n"), INT(0)), STMTS(S_EXPR(INT(0))),
                     STMTS(S_VAL("m", U, SUB(ID("n"), INT(1))),
                           S_VAL("s", U, CALL("sum", ID("m"))),
                           S_EXPR(ADD(ID("s"), ID("n"))))))),
      MAIN(STMTS(S_VAL("r", U, CALL("sum", INT(100))), PRINT(ID("r")))));
  return gen_program(&p);
}

// Poradi argumentu a argumenty z lokalnich promennych volajiciho
static int build_args(void) {
  Program p = PROGRAM(
      FUNC("sub3", false, TYPE_INT, NAMES("a", "b", "c"),
           TYPES(TYPE_INT, TYPE_INT, TYPE_INT), 3,
           STMTS(S_EXPR(SUB(SUB(ID("a"), ID("b")), ID("c"))))),
      MAIN(STMTS(S_VAL("r", U, CALL("sub3", INT(10), INT(3), INT(2))),
                 PRINT(ID("r")), SEP, S_VAL("x", U, INT(10)),
                 S_VAL("q", U, CALL("sub3", ID("x"), ID("x"), ID("x"))),
                 PRINT(ID("q")))));
  return gen_program(&p);
}

// Behova chyba ve vnorene funkci ukonci cely program
static int build_runtime_error(void) {
  Program p = PROGRAM(
      FN1("cut", TYPE_STRING, "s", TYPE_STRING,
          STMTS(S_EXPR(CALL("subStr", ID("s"), INT(0), INT(10))))),
      MAIN(STMTS(PRINT(STR("a")), S_EXPR(CALL("cut", STR("abc"))),
                 PRINT(STR("b")))));
  return gen_program(&p);
}

typedef struct {
  const char *name;
  int (*build)(void);
  const char *output;
  int rc;
} Scenario;

static const Scenario scenarios[] = {
    {"func_factorial", build_factorial, "120|720", 0},
    {"func_mutual", build_mutual, "110", 0},
    {"func_convert", build_convert, "1.50|5.00|4.00", 0},
    {"func_unit", build_unit, "Hi Bob()neg", 0},
    {"func_return", build_return, "2|-1", 0},
    {"func_deep", build_deep, "5050", 0},
    {"func_args", build_args, "5|-10", 0},
    {"func_runtime_error", build_runtime_error, "a", 40},
};

#define SCENARIO_COUNT (sizeof(scenarios) / sizeof(scenarios[0]))

// Vypise buffer do docasneho souboru a vrati jeho obsah
static char *flush_to_string(void) {
  FILE *f = tmpfile();
  if (f == NULL) {
    return NULL;
  }
  char *buf = NULL;
  if (emit_flush(f) == ERR_OK) {
    long size = ftell(f);
    rewind(f);
    buf = (char *)malloc((size_t)size + 1);
    if (buf != NULL) {
      buf[fread(buf, 1, (size_t)size, f)] = '\0';
    }
  }
  fclose(f);
  return buf;
}

static int run_build(int (*build)(void)) {
  emit_init();
  int err = build();
  return err;
}

static void test_scenarios_build(void) {
  for (size_t i = 0; i < SCENARIO_COUNT; i++) {
    char what[96];
    snprintf(what, sizeof(what), "generovani programu %s", scenarios[i].name);
    check(what, run_build(scenarios[i].build) == ERR_OK);
    emit_free();
  }
}

static int prog_err(Program p) {
  emit_init();
  int err = gen_program(&p);
  emit_free();
  return err;
}

static void test_errors(void) {
  check("chybi @main",
        prog_err(PROGRAM(FN0("f", TYPE_UNIT, ELSE_UNIT))) == ERR_SEM_DEF);
  check("dve @main", prog_err(PROGRAM(MAIN(ELSE_UNIT),
                                      FUNC("b", true, TYPE_UNIT, NULL, NULL,
                                           0, ELSE_UNIT))) == ERR_SEM_REDEF);
  check("dve funkce stejneho jmena",
        prog_err(PROGRAM(MAIN(ELSE_UNIT), FN0("f", TYPE_UNIT, ELSE_UNIT),
                         FN0("f", TYPE_UNIT, ELSE_UNIT))) == ERR_SEM_REDEF);
  check("volani nedefinovane funkce",
        prog_err(PROGRAM(MAIN(STMTS(S_EXPR(CALL0("nic")))))) == ERR_SEM_DEF);
  check("spatny pocet argumentu",
        prog_err(PROGRAM(MAIN(STMTS(S_EXPR(CALL("f", INT(1), INT(2))))),
                         FN1("f", TYPE_UNIT, "x", TYPE_INT, ELSE_UNIT))) ==
            ERR_SEM_PARAM);
  check("spatny typ argumentu",
        prog_err(PROGRAM(MAIN(STMTS(S_EXPR(CALL("f", STR("a"))))),
                         FN1("f", TYPE_UNIT, "x", TYPE_INT, ELSE_UNIT))) ==
            ERR_SEM_PARAM);
  check("Double na miste Int",
        prog_err(PROGRAM(MAIN(STMTS(S_EXPR(CALL("f", DBL(1.5))))),
                         FN1("f", TYPE_UNIT, "x", TYPE_INT, ELSE_UNIT))) ==
            ERR_SEM_PARAM);
  check("neznamy navratovy typ",
        prog_err(PROGRAM(MAIN(ELSE_UNIT), FN0("f", U, ELSE_UNIT))) ==
            ERR_INTERNAL);
  check("prirazeni do parametru",
        prog_err(PROGRAM(MAIN(ELSE_UNIT),
                         FN1("f", TYPE_UNIT, "x", TYPE_INT,
                             STMTS(S_SET("x", INT(1)))))) == ERR_SEM_CONST);
  check("vysledek jineho typu",
        prog_err(PROGRAM(MAIN(ELSE_UNIT),
                         FN0("f", TYPE_INT, STMTS(S_EXPR(STR("a")))))) ==
            ERR_SEM_TYPE);
  check("NULL", gen_program(NULL) == ERR_INTERNAL);
}

static void test_structure(void) {
  emit_init();
  check("build", build_args() == ERR_OK);
  char *out = flush_to_string();
  check("flush", out != NULL);
  if (out != NULL) {
    const char *start = strstr(out, "CREATEFRAME\nCALL $$f_run\nEXIT int@0\n");
    const char *func = strstr(out, "LABEL $$f_sub3\nPUSHFRAME\n");
    check("start programu", start != NULL);
    check("funkce za startem", func != NULL && start != NULL && start < func);
    check("argumenty v TF",
          strstr(out, "CREATEFRAME\nDEFVAR TF@%1\nMOVE TF@%1 int@10\n") !=
              NULL);
    check("parametry v LF", strstr(out, "PUSHS LF@%1\n") != NULL);
    check("vysledek z TF@%retval", strstr(out, "TF@%retval\n") != NULL);
  }
  free(out);
  emit_free();

  // Pomocna funkce subStr nesmi skoncit uprostred uzivatelske funkce
  emit_init();
  check("build", build_runtime_error() == ERR_OK);
  out = flush_to_string();
  check("flush", out != NULL);
  if (out != NULL) {
    const char *end = strstr(out, "LABEL $$fend_cut\n");
    const char *helper = strstr(out, "LABEL $$ifj26_subStr\n");
    check("subStr za uzivatelskymi funkcemi",
          end != NULL && helper != NULL && end < helper);
  }
  free(out);
  emit_free();
}

static int write_file(const char *dir, const char *name, const char *ext,
                      const char *content) {
  char path[512];
  snprintf(path, sizeof(path), "%s/%s%s", dir, name, ext);
  FILE *f = fopen(path, "w");
  if (f == NULL) {
    fprintf(stderr, "Nelze vytvorit %s\n", path);
    return ERR_INTERNAL;
  }
  fputs(content, f);
  fclose(f);
  return ERR_OK;
}

// Vygeneruje programy do adresare pro tests/run_code_tests.sh
static int emit_programs(const char *dir) {
  for (size_t i = 0; i < SCENARIO_COUNT; i++) {
    const Scenario *sc = &scenarios[i];
    char *code = NULL;
    if (run_build(sc->build) == ERR_OK) {
      code = flush_to_string();
    }
    emit_free();
    if (code == NULL) {
      return ERR_INTERNAL;
    }
    int err = write_file(dir, sc->name, ".code", code);
    free(code);
    if (err == ERR_OK && sc->output != NULL) {
      err = write_file(dir, sc->name, ".out", sc->output);
    }
    if (err == ERR_OK && sc->rc != 0) {
      char rc[16];
      snprintf(rc, sizeof(rc), "%d\n", sc->rc);
      err = write_file(dir, sc->name, ".rc", rc);
    }
    if (err != ERR_OK) {
      return err;
    }
  }
  return ERR_OK;
}

int main(int argc, char **argv) {
  if (argc == 3 && strcmp(argv[1], "--emit-dir") == 0) {
    int err = emit_programs(argv[2]);
    if (err == ERR_OK) {
      printf("Vygenerovano %zu programu do %s\n", SCENARIO_COUNT, argv[2]);
    }
    return err == ERR_OK ? 0 : 1;
  }

  test_scenarios_build();
  test_errors();
  test_structure();

  printf("test_gen_func: %d/%d kontrol uspesnych\n", checks - failures,
         checks);
  return failures == 0 ? 0 : 1;
}
