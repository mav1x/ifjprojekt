/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 * Poznamka: Testy byly generovane pomoci AI.
 */

#include "codegen.h"
#include "emit.h"
#include "error.h"
#include "ir.h"
#include "ir_gen.h"
#include "optimizer.h"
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

// Rucne sestavene AST (bez parseru)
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
#define SEP PRINT(STR("|"))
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

static bool use_optimizer = true;

// AST -> mezikod -> (optimalizace) -> IFJcode26 do bufferu emit
static int compile(const Program *p) {
  IrProgram ir;
  ir_init(&ir);
  int err = ir_gen_program(p, &ir);
  if (err == ERR_OK && use_optimizer) {
    err = ir_optimize(&ir, OPT_ALL);
  }
  if (err == ERR_OK) {
    err = codegen_program(&ir);
  }
  ir_free(&ir);
  return err;
}

// Programy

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
  return compile(&p);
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
  return compile(&p);
}

// Konverze Int -> Double u argumentu, navratove hodnoty a promenne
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
  return compile(&p);
}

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
  return compile(&p);
}

static int build_return(void) {
  Program p = PROGRAM(
      FUNC("find", false, TYPE_INT, NAMES("s", "c"),
           TYPES(TYPE_STRING, TYPE_INT), 2,
           STMTS(S_VAR("i", U, INT(0)),
                 S_VAL("n", U, CALL("strLength", ID("s"))),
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
  return compile(&p);
}

// Hluboka rekurze: lokalni a docasne promenne kazdeho volani zvlast
static int build_deep(void) {
  Program p = PROGRAM(
      FN1("sum", TYPE_INT, "n", TYPE_INT,
          STMTS(S_IF(BIN(EXPR_EQ, ID("n"), INT(0)), STMTS(S_EXPR(INT(0))),
                     STMTS(S_VAL("m", U, SUB(ID("n"), INT(1))),
                           S_VAL("s", U, CALL("sum", ID("m"))),
                           S_EXPR(ADD(ID("s"), ID("n"))))))),
      MAIN(STMTS(S_VAL("r", U, CALL("sum", INT(100))), PRINT(ID("r")))));
  return compile(&p);
}

static int build_args(void) {
  Program p = PROGRAM(
      FUNC("sub3", false, TYPE_INT, NAMES("a", "b", "c"),
           TYPES(TYPE_INT, TYPE_INT, TYPE_INT), 3,
           STMTS(S_EXPR(SUB(SUB(ID("a"), ID("b")), ID("c"))))),
      MAIN(STMTS(S_VAL("r", U, CALL("sub3", INT(10), INT(3), INT(2))),
                 PRINT(ID("r")), SEP, S_VAL("x", U, INT(10)),
                 S_VAL("q", U, CALL("sub3", ID("x"), ID("x"), ID("x"))),
                 PRINT(ID("q")))));
  return compile(&p);
}

static int build_runtime_error(void) {
  Program p = PROGRAM(
      FN1("cut", TYPE_STRING, "s", TYPE_STRING,
          STMTS(S_EXPR(CALL("subStr", ID("s"), INT(0), INT(10))))),
      MAIN(STMTS(PRINT(STR("a")), S_EXPR(CALL("cut", STR("abc"))),
                 PRINT(STR("b")))));
  return compile(&p);
}

// DEFVAR uvnitr cyklu se nesmi opakovat
static int build_while(void) {
  Program p = PROGRAM(MAIN(STMTS(
      S_VAR("i", U, INT(0)),
      S_WHILE(BIN(EXPR_LT, ID("i"), INT(3)),
              STMTS(S_VAL("sq", U, MUL(ID("i"), ID("i"))), PRINT(ID("sq")),
                    S_SET("i", ADD(ID("i"), INT(1))))))));
  return compile(&p);
}

static int build_shadow(void) {
  Program p = PROGRAM(MAIN(STMTS(
      S_VAL("x", U, INT(1)),
      S_IF(BIN(EXPR_EQ, ID("x"), INT(1)),
           STMTS(S_VAL("x", U, STR("inner")), PRINT(ID("x"))), ELSE_UNIT),
      PRINT(ID("x")),
      S_IF(BIN(EXPR_LT, ID("x"), INT(5)),
           STMTS(S_VAL("x", U, ADD(ID("x"), INT(10))), PRINT(ID("x"))),
           ELSE_UNIT),
      PRINT(ID("x")))));
  return compile(&p);
}

// Aritmetika, konkatenace a vsechny relace v podminkach
static int build_exprs(void) {
  Program p = PROGRAM(MAIN(STMTS(
      S_VAL("a", U, ADD(INT(1), MUL(INT(2), INT(3)))), PRINT(ID("a")), SEP,
      S_VAL("b", U, DIV(INT(7), INT(2))), PRINT(ID("b")), SEP,
      S_VAL("c", U, DIV(NEG(INT(7)), INT(2))), PRINT(ID("c")), SEP,
      S_VAL("d", U, ADD(DBL(1.5), INT(2))),
      S_VAL("ds", U, CALL("toStr", ID("d"))), PRINT(ID("ds")), SEP,
      S_VAL("s", U, ADD(STR("ab"), STR("cd"))), PRINT(ID("s")), SEP,
      S_IF(BIN(EXPR_LTE, INT(2), INT(2)), STMTS(PRINT(STR("T"))),
           STMTS(PRINT(STR("F")))),
      S_IF(BIN(EXPR_EQ, DBL(2.0), INT(2)), STMTS(PRINT(STR("T"))),
           STMTS(PRINT(STR("F")))),
      S_IF(BIN(EXPR_LT, ID("s"), STR("abd")), STMTS(PRINT(STR("T"))),
           STMTS(PRINT(STR("F")))),
      S_IF(BIN(EXPR_NEQ, ID("a"), INT(7)), STMTS(PRINT(STR("T"))),
           STMTS(PRINT(STR("F")))),
      S_IF(BIN(EXPR_GTE, ID("d"), ID("a")), STMTS(PRINT(STR("T"))),
           STMTS(PRINT(STR("F")))))));
  return compile(&p);
}

// Deleni nulou v zahozenem vyrazu se musi provest (optimalizator ho necha)
static int build_div_zero(void) {
  Program p = PROGRAM(
      MAIN(STMTS(S_EXPR(DIV(INT(1), INT(0))), PRINT(STR("x")))));
  return compile(&p);
}

// Funkce bez uvedeneho navratoveho typu
static int build_untyped(void) {
  Program p = PROGRAM(
      FN1("twice", U, "x", TYPE_INT, STMTS(S_EXPR(MUL(ID("x"), INT(2))))),
      MAIN(STMTS(S_VAL("y", U, CALL("twice", INT(21))), PRINT(ID("y")))));
  return compile(&p);
}

static int build_builtins(void) {
  Program p = PROGRAM(MAIN(STMTS(
      S_VAL("n", U, CALL("strLength", STR("hello"))),
      S_VAL("s", U, CALL("subStr", STR("hello"), INT(1), ID("n"))),
      PRINT(ID("s")), S_VAL("o", U, CALL("ord", STR("A"), INT(0))),
      S_VAL("ch", U, CALL("chr", ID("o"))), PRINT(ID("ch")),
      S_VAL("t", U, CALL("toStr", DBL(2.5))), PRINT(ID("t")),
      S_VAL("k", U, CALL("toInt", DBL(-3.9))), PRINT(ID("k")))));
  return compile(&p);
}

static int build_read(void) {
  Program p = PROGRAM(MAIN(STMTS(
      S_VAL("a", U, CALL0("readInt")), S_VAL("b", U, CALL0("readInt")),
      PRINT(ADD(ID("a"), ID("b"))), S_VAL("l", U, CALL0("readLine")),
      PRINT(ID("l")), S_VAL("e", U, CALL0("readInt")), PRINT(ID("e")))));
  return compile(&p);
}

typedef struct {
  const char *name;
  int (*build)(void);
  const char *input;
  const char *output;
  int rc;
} Scenario;

static const Scenario scenarios[] = {
    {"cg_factorial", build_factorial, NULL, "120|720", 0},
    {"cg_mutual", build_mutual, NULL, "110", 0},
    {"cg_convert", build_convert, NULL, "1.50|5.00|4.00", 0},
    {"cg_unit", build_unit, NULL, "Hi Bob()neg", 0},
    {"cg_return", build_return, NULL, "2|-1", 0},
    {"cg_deep", build_deep, NULL, "5050", 0},
    {"cg_args", build_args, NULL, "5|-10", 0},
    {"cg_runtime_error", build_runtime_error, NULL, "a", 40},
    {"cg_while", build_while, NULL, "014", 0},
    {"cg_shadow", build_shadow, NULL, "inner1111", 0},
    {"cg_exprs", build_exprs, NULL, "7|3|-3|3.50|abcd|TTTFF", 0},
    {"cg_div_zero", build_div_zero, NULL, "", 57},
    {"cg_untyped", build_untyped, NULL, "42", 0},
    {"cg_builtins", build_builtins, NULL, "elloA2.50-3", 0},
    {"cg_read", build_read, "2\n40\nahoj\nx\n", "42ahoj\n0", 0},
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

static char *build_code(int (*build)(void)) {
  emit_init();
  char *code = build() == ERR_OK ? flush_to_string() : NULL;
  emit_free();
  return code;
}

static void test_scenarios_build(void) {
  for (int opt = 0; opt < 2; opt++) {
    use_optimizer = opt;
    for (size_t i = 0; i < SCENARIO_COUNT; i++) {
      char what[96];
      snprintf(what, sizeof(what), "preklad %s%s", scenarios[i].name,
               opt ? "" : " bez optimalizace");
      char *code = build_code(scenarios[i].build);
      check(what, code != NULL);
      free(code);
    }
  }
  use_optimizer = true;
}

static void test_structure(void) {
  char *out = build_code(build_while);
  check("flush", out != NULL);
  if (out != NULL) {
    const char *start = strstr(out, "CREATEFRAME\nCALL $$f_run\nEXIT int@0\n");
    const char *func = strstr(out, "LABEL $$f_run\nPUSHFRAME\n");
    const char *defvar = strstr(out, "DEFVAR LF@sq$2\n");
    const char *loop = strstr(out, "LABEL $$L");
    check("start programu", start != NULL);
    check("funkce za startem", start != NULL && func != NULL && start < func);
    check("DEFVAR pred cyklem",
          defvar != NULL && loop != NULL && defvar < loop);
    check("DEFVAR jen jednou", defvar != NULL &&
                                   strstr(defvar + 1, "DEFVAR LF@sq$2\n") ==
                                       NULL);
  }
  free(out);

  out = build_code(build_runtime_error);
  if (out != NULL) {
    const char *cut = strstr(out, "LABEL $$f_cut\n");
    const char *helper = strstr(out, "LABEL $$ifj26_subStr\n");
    check("subStr za uzivatelskymi funkcemi",
          cut != NULL && helper != NULL && cut < helper);
  }
  free(out);
}

static void test_errors(void) {
  emit_init();
  IrProgram ir;
  ir_init(&ir);
  check("NULL", codegen_program(NULL) == ERR_INTERNAL);
  ir.error = ERR_INTERNAL;
  check("chybny mezikod", codegen_program(&ir) == ERR_INTERNAL);
  ir_init(&ir);
  // Instrukce za startem programu mimo funkci
  ir_emit(&ir, IR_FUNC_BEGIN, ir_none(), ir_func("f"), ir_int(0));
  ir_emit(&ir, IR_FUNC_END, ir_none(), ir_none(), ir_none());
  ir_emit(&ir, IR_MOVE, ir_var("x"), ir_int(1), ir_none());
  check("instrukce mimo funkci", codegen_program(&ir) == ERR_INTERNAL);
  ir_free(&ir);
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

// Programy s optimalizaci i bez ni do adresare pro tests/run_code_tests.sh
static int emit_programs(const char *dir) {
  for (int opt = 0; opt < 2; opt++) {
    use_optimizer = opt;
    for (size_t i = 0; i < SCENARIO_COUNT; i++) {
      const Scenario *sc = &scenarios[i];
      char name[96];
      snprintf(name, sizeof(name), "%s%s", sc->name, opt ? "" : "_noopt");
      char *code = build_code(sc->build);
      if (code == NULL) {
        return ERR_INTERNAL;
      }
      int err = write_file(dir, name, ".code", code);
      free(code);
      if (err == ERR_OK && sc->input != NULL) {
        err = write_file(dir, name, ".in", sc->input);
      }
      if (err == ERR_OK && sc->output != NULL) {
        err = write_file(dir, name, ".out", sc->output);
      }
      if (err == ERR_OK && sc->rc != 0) {
        char rc[16];
        snprintf(rc, sizeof(rc), "%d\n", sc->rc);
        err = write_file(dir, name, ".rc", rc);
      }
      if (err != ERR_OK) {
        return err;
      }
    }
  }
  use_optimizer = true;
  return ERR_OK;
}

int main(int argc, char **argv) {
  if (argc == 3 && strcmp(argv[1], "--emit-dir") == 0) {
    int err = emit_programs(argv[2]);
    if (err == ERR_OK) {
      printf("Vygenerovano %zu programu do %s\n", 2 * SCENARIO_COUNT, argv[2]);
    }
    return err == ERR_OK ? 0 : 1;
  }

  test_scenarios_build();
  test_structure();
  test_errors();

  printf("test_codegen: %d/%d kontrol uspesnych\n", checks - failures,
         checks);
  return failures == 0 ? 0 : 1;
}
