/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 * Poznamka: Testy byly generovane pomoci AI.
 */

#include "emit.h"
#include "error.h"
#include "gen_builtins.h"
#include "gen_expr.h"
#include "gen_stmt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
static int checks = 0;
static int gen_err = ERR_OK; // Prvni chyba pri generovani programu

static void check(const char *what, int cond) {
  checks++;
  if (!cond) {
    failures++;
    fprintf(stderr, "FAIL %s\n", what);
  }
}

static void note(int err) {
  if (err != ERR_OK && gen_err == ERR_OK) {
    gen_err = err;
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
#define MUL(l, r) BIN(EXPR_MUL, l, r)
#define DIV(l, r) BIN(EXPR_DIV, l, r)
#define ARGS(...) (ExprNode *[]){__VA_ARGS__}
#define NARGS(...) (sizeof(ARGS(__VA_ARGS__)) / sizeof(ExprNode *))
#define CALL(name, ...)                                                        \
  (&(ExprNode){.type = EXPR_CALL,                                              \
               .value.str_val = (char *)(name),                                \
               .args = ARGS(__VA_ARGS__),                                      \
               .arg_count = NARGS(__VA_ARGS__)})
#define CALL0(name) (&(ExprNode){.type = EXPR_CALL, .value.str_val = (char *)(name)})

#define U TYPE_UNKNOWN // Typ promenne neuveden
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
  (&(Stmt){.type = STMT_VAR,                                                   \
           .name = (char *)(n),                                                \
           .is_mutable = false,                                                \
           .decl_type = (t),                                                   \
           .expr = (e)})
#define S_SET(n, e) (&(Stmt){.type = STMT_ASSIGN, .name = (char *)(n), .expr = (e)})
#define S_EXPR(e) (&(Stmt){.type = STMT_EXPR, .expr = (e)})
#define S_IF(c, t, f)                                                          \
  (&(Stmt){.type = STMT_IF, .expr = (c), .then_block = t, .else_block = f})
#define S_WHILE(c, b) (&(Stmt){.type = STMT_WHILE, .expr = (c), .then_block = b})
#define S_RET(e) (&(Stmt){.type = STMT_RETURN, .expr = (e)})
#define PRINT(e) S_EXPR(CALL("print", e))
#define ELSE_UNIT STMTS(S_EXPR(UNIT()))

// Parametr funkce dodany "generatorem funkci"
static int outer(void *ctx, const char *name, const char **op,
                 DataType *type) {
  (void)ctx;
  if (strcmp(name, "p") == 0) {
    *op = "GF@p";
    *type = TYPE_INT;
    return ERR_OK;
  }
  return ERR_SEM_DEF;
}

// Volani uzivatelske funkce f(): vypise "f" a vrati 99
static int user_call(void *ctx, const ExprNode *call, VarResolver resolve,
                     void *rctx, const char *dest, DataType *ret_type) {
  (void)ctx;
  (void)resolve;
  (void)rctx;
  if (strcmp(call->value.str_val, "f") != 0) {
    return ERR_SEM_DEF;
  }
  emit("WRITE string@f");
  if (dest != NULL) {
    emit("MOVE %s int@99", dest);
  }
  *ret_type = TYPE_INT;
  return ERR_OK;
}

// Telo ve vlastnim ramci; navratova hodnota v GF@ret se vypise
static void run_body(Block body, DataType ret_type) {
  char *ret_label = label_new("t_ret");
  if (ret_label == NULL) {
    note(ERR_INTERNAL);
    return;
  }
  BodyConfig cfg = {outer, NULL, user_call, NULL, "GF@ret", ret_type,
                    ret_label};
  emit("CREATEFRAME");
  emit("PUSHFRAME");
  note(gen_body(&body, &cfg));
  emit("LABEL %s", ret_label);
  emit("POPFRAME");
  free(ret_label);

  BuiltinArg a[] = {{"GF@ret", ret_type}};
  if (ret_type == TYPE_DOUBLE) {
    note(gen_builtin_call(BUILTIN_TO_STR, a, 1, "GF@ret"));
    a[0].type = TYPE_STRING;
  }
  note(gen_builtin_call(BUILTIN_PRINT, a, 1, NULL));
}

// Scenare testovacich programu (vystup tela + vypsana navratova hodnota)

static void build_decl(void) {
  run_body(STMTS(S_VAR("x", U, INT(1)), S_SET("x", ADD(ID("x"), INT(41))),
                 PRINT(ID("x")), S_VAL("s", U, STR("a")),
                 S_VAL("t", U, ADD(ID("s"), STR("b"))), PRINT(ID("t")),
                 S_VAL("d", TYPE_DOUBLE, INT(3)),
                 S_VAL("ds", U, CALL("toStr", ID("d"))), PRINT(ID("ds")),
                 S_VAL("u", U, UNIT()), PRINT(ID("u"))),
           TYPE_UNIT);
}

static void build_shadow(void) {
  run_body(
      STMTS(S_VAL("x", U, INT(1)),
            S_IF(BIN(EXPR_EQ, ID("x"), INT(1)),
                 STMTS(S_VAL("x", U, STR("inner")), PRINT(ID("x"))),
                 ELSE_UNIT),
            PRINT(ID("x")),
            S_IF(BIN(EXPR_LT, ID("x"), INT(5)),
                 STMTS(S_VAL("x", U, ADD(ID("x"), INT(10))), PRINT(ID("x"))),
                 ELSE_UNIT),
            PRINT(ID("x"))),
      TYPE_UNIT);
}

static void build_while(void) {
  run_body(STMTS(S_VAR("i", U, INT(0)),
                 S_WHILE(BIN(EXPR_LT, ID("i"), INT(3)),
                         STMTS(S_VAL("sq", U, MUL(ID("i"), ID("i"))),
                               PRINT(ID("sq")),
                               S_SET("i", ADD(ID("i"), INT(1)))))),
           TYPE_UNIT);
}

static void build_nested_while(void) {
  run_body(
      STMTS(S_VAR("i", U, INT(0)),
            S_WHILE(BIN(EXPR_LT, ID("i"), INT(2)),
                    STMTS(S_VAR("j", U, INT(0)),
                          S_WHILE(BIN(EXPR_LT, ID("j"), INT(2)),
                                  STMTS(S_VAL("p", U,
                                              ADD(MUL(ID("i"), INT(10)),
                                                  ID("j"))),
                                        PRINT(ID("p")), PRINT(STR(" ")),
                                        S_SET("j", ADD(ID("j"), INT(1))))),
                          S_SET("i", ADD(ID("i"), INT(1)))))),
      TYPE_UNIT);
}

static void build_if_chain(void) {
  run_body(STMTS(S_VAL("n", U, INT(5)),
                 S_IF(BIN(EXPR_LT, ID("n"), INT(3)), STMTS(PRINT(STR("a"))),
                      STMTS(S_IF(BIN(EXPR_LT, ID("n"), INT(10)),
                                 STMTS(PRINT(STR("b"))),
                                 STMTS(PRINT(STR("c")))))),
                 S_VAL("m", U, INT(20)),
                 S_IF(BIN(EXPR_LT, ID("m"), INT(3)), STMTS(PRINT(STR("a"))),
                      STMTS(S_IF(BIN(EXPR_LT, ID("m"), INT(10)),
                                 STMTS(PRINT(STR("b"))),
                                 STMTS(PRINT(STR("c"))))))),
           TYPE_UNIT);
}

// Vysledkem tela je hodnota posledniho vyrazu
static void build_result_expr(void) {
  run_body(STMTS(S_VAL("x", U, INT(7)), S_EXPR(ADD(ID("x"), INT(1)))),
           TYPE_INT);
}

static void build_result_if(void) {
  run_body(STMTS(S_VAL("x", U, INT(3)),
                 S_IF(BIN(EXPR_GT, ID("x"), INT(0)), STMTS(S_EXPR(STR("pos"))),
                      STMTS(S_EXPR(STR("neg"))))),
           TYPE_STRING);
}

static void build_result_unit(void) {
  run_body(STMTS(S_VAR("x", U, INT(1)), S_SET("x", INT(2))), TYPE_UNIT);
}

static void build_return(void) {
  run_body(STMTS(S_VAR("i", U, INT(0)),
                 S_WHILE(BIN(EXPR_LT, ID("i"), INT(10)),
                         STMTS(S_IF(BIN(EXPR_EQ, ID("i"), INT(3)),
                                    STMTS(S_RET(MUL(ID("i"), INT(2)))),
                                    ELSE_UNIT),
                               S_SET("i", ADD(ID("i"), INT(1))))),
                 PRINT(STR("never")), S_EXPR(INT(0))),
           TYPE_INT);
}

// Int -> Double u navratove hodnoty
static void build_ret_convert(void) {
  run_body(STMTS(S_EXPR(INT(2))), TYPE_DOUBLE);
}

static void build_user_call(void) {
  run_body(STMTS(S_VAL("y", U, CALL0("f")), PRINT(ID("y")), S_EXPR(CALL0("f")),
                 S_VAL("z", TYPE_DOUBLE, CALL0("f")),
                 S_VAL("zs", U, CALL("toStr", ID("z"))), PRINT(ID("zs"))),
           TYPE_UNIT);
}

static void build_param(void) {
  emit("MOVE GF@p int@5");
  run_body(STMTS(S_VAL("q", U, MUL(ID("p"), INT(2))), PRINT(ID("q"))),
           TYPE_UNIT);
}

// Samostatny vyraz se vyhodnoti, i kdyz se vysledek zahodi
static void build_discard_div(void) {
  run_body(STMTS(S_EXPR(DIV(INT(1), INT(0))), PRINT(STR("x"))), TYPE_UNIT);
}

typedef struct {
  const char *name;
  void (*build)(void);
  const char *output;
  int rc;
} Scenario;

static const Scenario scenarios[] = {
    {"stmt_decl", build_decl, "42ab3.00()()", 0},
    {"stmt_shadow", build_shadow, "inner1111()", 0},
    {"stmt_while", build_while, "014()", 0},
    {"stmt_nested_while", build_nested_while, "0 1 10 11 ()", 0},
    {"stmt_if_chain", build_if_chain, "bc()", 0},
    {"stmt_result_expr", build_result_expr, "8", 0},
    {"stmt_result_if", build_result_if, "pos", 0},
    {"stmt_result_unit", build_result_unit, "()", 0},
    {"stmt_return", build_return, "6", 0},
    {"stmt_ret_convert", build_ret_convert, "2.00", 0},
    {"stmt_user_call", build_user_call, "f99ff99.00()", 0},
    {"stmt_param", build_param, "10()", 0},
    {"stmt_discard_div", build_discard_div, "", 57},
};

#define SCENARIO_COUNT (sizeof(scenarios) / sizeof(scenarios[0]))

static void init_all(void) {
  emit_init();
  gen_builtins_init();
  gen_expr_init();
  gen_stmt_init();
}

static int build_program(const Scenario *sc) {
  init_all();
  gen_err = ERR_OK;
  emit("DEFVAR GF@ret");
  emit("DEFVAR GF@p");
  sc->build();
  emit("EXIT int@0");
  return gen_err != ERR_OK ? gen_err : emit_status();
}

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

static void test_scenarios_build(void) {
  for (size_t i = 0; i < SCENARIO_COUNT; i++) {
    char what[96];
    snprintf(what, sizeof(what), "generovani scenare %s", scenarios[i].name);
    check(what, build_program(&scenarios[i]) == ERR_OK);
    emit_free();
  }
}

static int body_err(Block body, const BodyConfig *cfg) {
  init_all();
  int err = gen_body(&body, cfg);
  emit_free();
  return err;
}

static void test_errors(void) {
  BodyConfig cfg = {outer, NULL, user_call, NULL, "GF@ret", TYPE_UNIT, "$$r"};
  BodyConfig bare = {NULL, NULL, NULL, NULL, NULL, TYPE_UNKNOWN, NULL};

  check("prirazeni do nedefinovane promenne",
        body_err(STMTS(S_SET("x", INT(1))), &cfg) == ERR_SEM_DEF);
  check("prirazeni do val",
        body_err(STMTS(S_VAL("x", U, INT(1)), S_SET("x", INT(2))), &cfg) ==
            ERR_SEM_CONST);
  check("prirazeni do parametru",
        body_err(STMTS(S_SET("p", INT(2))), &cfg) == ERR_SEM_CONST);
  check("val x: Int = \"a\"",
        body_err(STMTS(S_VAL("x", TYPE_INT, STR("a"))), &cfg) == ERR_SEM_TYPE);
  check("prirazeni jineho typu",
        body_err(STMTS(S_VAR("x", U, INT(1)), S_SET("x", STR("a"))), &cfg) ==
            ERR_SEM_TYPE);
  check("promenna mimo rozsah",
        body_err(STMTS(S_IF(BIN(EXPR_LT, INT(1), INT(2)),
                            STMTS(S_VAL("x", U, INT(1))), ELSE_UNIT),
                       PRINT(ID("x"))),
                 &cfg) == ERR_SEM_DEF);
  check("podminka if neni Bool",
        body_err(STMTS(S_IF(INT(1), ELSE_UNIT, ELSE_UNIT)), &cfg) ==
            ERR_SEM_TYPE);
  check("podminka while neni Bool",
        body_err(STMTS(S_WHILE(STR("a"), ELSE_UNIT)), &cfg) == ERR_SEM_TYPE);
  check("return mimo funkci",
        body_err(STMTS(S_RET(INT(1))), &bare) == ERR_INTERNAL);
  check("volani bez generatoru funkci",
        body_err(STMTS(S_EXPR(CALL0("f"))), &bare) == ERR_INTERNAL);
  check("chybi nastaveni", gen_body(NULL, &cfg) == ERR_INTERNAL);
}

static void test_structure(void) {
  init_all();
  gen_err = ERR_OK;
  build_while();
  build_shadow();
  char *out = flush_to_string();
  check("flush", out != NULL && gen_err == ERR_OK);
  if (out != NULL) {
    char *defvar = strstr(out, "DEFVAR LF@sq$2\n");
    char *loop = strstr(out, "LABEL $$while_");
    check("DEFVAR pred cyklem", defvar != NULL && loop != NULL && defvar < loop);
    check("zastineni ma vlastni jmeno",
          strstr(out, "MOVE LF@x$2 string@inner\n") != NULL);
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

// Vygeneruje programy scenaru do adresare pro tests/run_code_tests.sh
static int emit_programs(const char *dir) {
  for (size_t i = 0; i < SCENARIO_COUNT; i++) {
    const Scenario *sc = &scenarios[i];
    char *code = NULL;
    if (build_program(sc) == ERR_OK) {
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

  printf("test_gen_stmt: %d/%d kontrol uspesnych\n", checks - failures,
         checks);
  return failures == 0 ? 0 : 1;
}
