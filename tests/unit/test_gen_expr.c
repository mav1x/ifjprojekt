/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 * Poznamka: Testy byly generovane pomoci AI.
 */

#include "emit.h"
#include "error.h"
#include "gen_builtins.h"
#include "gen_expr.h"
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

// Rucne sestavene uzly AST (bez psa.c)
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
#define NEG(v) SUB(INT(0), v) // Unarni minus z PSA
#define ARGS(...) (ExprNode *[]){__VA_ARGS__}
#define NARGS(...) (sizeof(ARGS(__VA_ARGS__)) / sizeof(ExprNode *))
#define CALL(name, ...)                                                        \
  (&(ExprNode){.type = EXPR_CALL,                                              \
               .value.str_val = (char *)(name),                                \
               .args = ARGS(__VA_ARGS__),                                      \
               .arg_count = NARGS(__VA_ARGS__)})

// Promenne testovacich programu; TYPE_UNKNOWN = typ neznamy
typedef struct {
  const char *name;
  const char *op;
  DataType type;
} Var;

static const Var vars[] = {
    {"n", "GF@n", TYPE_INT},  {"i", "GF@i", TYPE_INT},
    {"d", "GF@d", TYPE_DOUBLE}, {"s", "GF@s", TYPE_STRING},
    {"u", "GF@u", TYPE_UNIT}, {"q", "GF@q", TYPE_UNKNOWN},
};

#define VAR_COUNT (sizeof(vars) / sizeof(vars[0]))

static int resolve(void *ctx, const char *name, const char **op,
                   DataType *type) {
  const Var *table = (const Var *)ctx;
  for (size_t i = 0; i < VAR_COUNT; i++) {
    if (strcmp(table[i].name, name) == 0) {
      *op = table[i].op;
      *type = table[i].type;
      return ERR_OK;
    }
  }
  return ERR_SEM_DEF;
}

#define CTX ((void *)vars)

static void print_str(const char *s) {
  char *op = op_string(s);
  if (op == NULL) {
    note(ERR_INTERNAL);
    return;
  }
  BuiltinArg a[] = {{op, TYPE_STRING}};
  note(gen_builtin_call(BUILTIN_PRINT, a, 1, NULL));
  free(op);
}

static void sep(void) { print_str("|"); }

// Vypocita vyraz do GF@r a vypise ho (Double pres toStr kvuli citelnosti)
static void show(const ExprNode *e) {
  DataType t = TYPE_UNKNOWN;
  note(gen_expr_to(e, TYPE_UNKNOWN, resolve, CTX, "GF@r", &t));
  BuiltinArg a[] = {{"GF@r", t}};
  if (t == TYPE_DOUBLE) {
    note(gen_builtin_call(BUILTIN_TO_STR, a, 1, "GF@r"));
    a[0].type = TYPE_STRING;
  }
  note(gen_builtin_call(BUILTIN_PRINT, a, 1, NULL));
}

// Vypise T, pokud podminka plati, jinak F
static void cond(const ExprNode *e) {
  char *no = label_new("t_no");
  char *end = label_new("t_end");
  if (no == NULL || end == NULL) {
    note(ERR_INTERNAL);
  } else {
    note(gen_cond_jump(e, resolve, CTX, no));
    print_str("T");
    emit("JUMP %s", end);
    emit("LABEL %s", no);
    print_str("F");
    emit("LABEL %s", end);
  }
  free(no);
  free(end);
}

static void set(const char *dest, const ExprNode *e, DataType want) {
  note(gen_expr_to(e, want, resolve, CTX, dest, NULL));
}

// Scenare testovacich programu

static void build_arith_int(void) {
  set("GF@n", INT(7), TYPE_INT);
  show(ADD(INT(1), MUL(INT(2), INT(3))));
  sep();
  show(MUL(ADD(INT(1), INT(2)), INT(3)));
  sep();
  show(DIV(INT(7), INT(2)));
  sep();
  show(DIV(NEG(INT(7)), INT(2))); // Zaokrouhleni k nule
  sep();
  show(SUB(SUB(INT(10), INT(4)), INT(3)));
  sep();
  show(MUL(ID("n"), ID("n")));
  sep();
  show(NEG(ID("n")));
  sep();
  show(DIV(ID("n"), NEG(INT(2))));
}

static void build_arith_double(void) {
  set("GF@n", INT(7), TYPE_INT);
  set("GF@d", DBL(1.25), TYPE_DOUBLE);
  show(ADD(DBL(1.5), INT(2)));
  sep();
  show(MUL(INT(2), DBL(0.25)));
  sep();
  show(DIV(INT(7), DBL(2.0)));
  sep();
  show(DIV(DBL(1.0), INT(4)));
  sep();
  show(NEG(DBL(2.5)));
  sep();
  show(SUB(ID("d"), INT(1)));
  sep();
  show(ADD(ID("n"), ID("d")));
  sep();
  show(DIV(INT(1), INT(4))); // Int / Int zustava Int
}

static void build_concat(void) {
  set("GF@s", STR("abc"), TYPE_STRING);
  show(ADD(STR("ab"), STR("cd")));
  sep();
  show(ADD(ID("s"), STR("!")));
  sep();
  show(ADD(ADD(STR("a"), STR("b")), ADD(STR("c"), STR("d"))));
  sep();
  show(ADD(ID("s"), ID("s")));
  sep();
  show(ADD(STR("a"), ADD(STR("b"), ADD(STR("c"), STR("d")))));
}

static void build_compare(void) {
  set("GF@n", INT(7), TYPE_INT);
  set("GF@d", DBL(1.25), TYPE_DOUBLE);
  set("GF@s", STR("abc"), TYPE_STRING);
  set("GF@u", UNIT(), TYPE_UNIT);
  cond(BIN(EXPR_LT, INT(1), INT(2)));
  cond(BIN(EXPR_LT, INT(2), INT(1)));
  cond(BIN(EXPR_LTE, INT(2), INT(2)));
  cond(BIN(EXPR_LTE, INT(3), INT(2)));
  cond(BIN(EXPR_GT, INT(3), INT(2)));
  cond(BIN(EXPR_GTE, INT(2), INT(3)));
  cond(BIN(EXPR_EQ, INT(2), DBL(2.0)));
  cond(BIN(EXPR_NEQ, INT(1), INT(1)));
  cond(BIN(EXPR_LT, STR("abc"), STR("abd")));
  cond(BIN(EXPR_GT, STR("b"), STR("a")));
  cond(BIN(EXPR_EQ, ID("s"), STR("abc")));
  cond(BIN(EXPR_EQ, ADD(INT(1), INT(1)), INT(2)));
  cond(BIN(EXPR_LT, DBL(0.5), ID("n")));
  cond(BIN(EXPR_EQ, ID("u"), UNIT()));
  cond(BIN(EXPR_GTE, ID("n"), INT(7)));
  cond(BIN(EXPR_NEQ, ID("d"), DBL(1.25)));
}

static void build_div_zero_int(void) { set("GF@n", DIV(INT(1), INT(0)), TYPE_INT); }

static void build_div_zero_double(void) {
  set("GF@d", DIV(DBL(1.0), DBL(0.0)), TYPE_DOUBLE);
}

// Implicitni konverze Int -> Double pri ukladani
static void build_convert(void) {
  set("GF@n", INT(7), TYPE_INT);
  set("GF@d", INT(5), TYPE_DOUBLE);
  show(ID("d"));
  sep();
  set("GF@d", ADD(ID("n"), INT(1)), TYPE_DOUBLE);
  show(ID("d"));
  sep();
  set("GF@d", CALL("strLength", STR("abcd")), TYPE_DOUBLE);
  show(ID("d"));
}

// Volani vestavenych funkci uvnitr vyrazu
static void build_calls(void) {
  show(ADD(CALL("strLength", STR("abc")), INT(1)));
  sep();
  show(ADD(STR("x"), CALL("toStr", INT(5))));
  sep();
  cond(BIN(EXPR_LT, CALL("ord", STR("a"), INT(0)), INT(98)));
}

// while i < 3 do print(i); i = i + 1
static void build_loop(void) {
  set("GF@i", INT(0), TYPE_INT);
  emit("LABEL $$t_while");
  note(gen_cond_jump(BIN(EXPR_LT, ID("i"), INT(3)), resolve, CTX,
                     "$$t_while_end"));
  show(ID("i"));
  set("GF@i", ADD(ID("i"), INT(1)), TYPE_INT);
  emit("JUMP $$t_while");
  emit("LABEL $$t_while_end");
}

typedef struct {
  const char *name;
  void (*build)(void);
  const char *output; // NULL = vystup se nekontroluje
  int rc;             // Ocekavany navratovy kod interpretu
} Scenario;

static const Scenario scenarios[] = {
    {"expr_arith_int", build_arith_int, "7|9|3|-3|3|49|-7|-3", 0},
    {"expr_arith_double", build_arith_double,
     "3.50|0.50|3.50|0.25|-2.50|0.25|8.25|0", 0},
    {"expr_concat", build_concat, "abcd|abc!|abcd|abcabc|abcd", 0},
    {"expr_compare", build_compare, "TFTFTFTFTTTTTTTF", 0},
    {"expr_div_zero_int", build_div_zero_int, "", 57},
    {"expr_div_zero_double", build_div_zero_double, "", 57},
    {"expr_convert", build_convert, "5.00|8.00|4.00", 0},
    {"expr_calls", build_calls, "4|x5|T", 0},
    {"expr_loop", build_loop, "012", 0},
};

#define SCENARIO_COUNT (sizeof(scenarios) / sizeof(scenarios[0]))

static int build_program(const Scenario *sc) {
  if (emit_init() != ERR_OK) {
    return ERR_INTERNAL;
  }
  gen_builtins_init();
  gen_expr_init();
  gen_err = ERR_OK;
  emit("DEFVAR GF@r");
  for (size_t i = 0; i < VAR_COUNT; i++) {
    emit("DEFVAR %s", vars[i].op);
  }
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

static int count_occurrences(const char *hay, const char *needle) {
  int n = 0;
  for (const char *p = hay; (p = strstr(p, needle)) != NULL; p++) {
    n++;
  }
  return n;
}

static void test_scenarios_build(void) {
  for (size_t i = 0; i < SCENARIO_COUNT; i++) {
    char what[96];
    snprintf(what, sizeof(what), "generovani scenare %s", scenarios[i].name);
    check(what, build_program(&scenarios[i]) == ERR_OK);
    emit_free();
  }
}

static int type_of(const ExprNode *e, DataType *t) {
  return gen_expr_type(e, resolve, CTX, t);
}

static void test_types(void) {
  DataType t;
  check("Int + Int", type_of(ADD(INT(1), INT(2)), &t) == ERR_OK &&
                         t == TYPE_INT);
  check("Int + Double", type_of(ADD(INT(1), DBL(2.0)), &t) == ERR_OK &&
                            t == TYPE_DOUBLE);
  check("Int / Int", type_of(DIV(INT(1), INT(2)), &t) == ERR_OK &&
                         t == TYPE_INT);
  check("String + String", type_of(ADD(STR("a"), STR("b")), &t) == ERR_OK &&
                               t == TYPE_STRING);
  check("porovnani je Bool",
        type_of(BIN(EXPR_LT, INT(1), DBL(2.0)), &t) == ERR_OK &&
            t == TYPE_BOOL);
  check("vysledek vestavene funkce",
        type_of(ADD(CALL("strLength", ID("s")), DBL(1.5)), &t) == ERR_OK &&
            t == TYPE_DOUBLE);
  check("zaporny literal", type_of(NEG(DBL(1.0)), &t) == ERR_OK &&
                               t == TYPE_DOUBLE);

  check("String + Int", type_of(ADD(STR("a"), INT(1)), &t) == ERR_SEM_TYPE);
  check("String * String",
        type_of(MUL(STR("a"), STR("b")), &t) == ERR_SEM_TYPE);
  check("String < Int",
        type_of(BIN(EXPR_LT, STR("a"), INT(1)), &t) == ERR_SEM_TYPE);
  check("String == Int",
        type_of(BIN(EXPR_EQ, STR("a"), INT(1)), &t) == ERR_SEM_TYPE);
  check("Unit + Int", type_of(ADD(ID("u"), INT(1)), &t) == ERR_SEM_TYPE);
  check("Unit < Unit",
        type_of(BIN(EXPR_LT, UNIT(), UNIT()), &t) == ERR_SEM_TYPE);
  check("nedefinovana promenna",
        type_of(ADD(ID("nic"), INT(1)), &t) == ERR_SEM_DEF);
  check("promenna neznameho typu",
        type_of(ADD(ID("q"), INT(1)), &t) == ERR_INTERNAL);
  check("volani uzivatelske funkce",
        type_of(ADD(CALL("f", INT(1)), INT(1)), &t) == ERR_INTERNAL);
}

static void test_errors(void) {
  emit_init();
  gen_builtins_init();
  gen_expr_init();
  check("podminka neni Bool",
        gen_cond_jump(ADD(INT(1), INT(2)), resolve, CTX, "$$x") ==
            ERR_SEM_TYPE);
  check("Double do Int",
        gen_expr_to(DBL(1.5), TYPE_INT, resolve, CTX, "GF@n", NULL) ==
            ERR_SEM_TYPE);
  check("Int do String",
        gen_expr_to(INT(1), TYPE_STRING, resolve, CTX, "GF@s", NULL) ==
            ERR_SEM_TYPE);
  check("argument vestavene funkce neni term",
        gen_expr_push(ADD(CALL("strLength", ADD(STR("a"), STR("b"))), INT(1)),
                      resolve, CTX, NULL) == ERR_SYNTAX);
  check("chybi cil", gen_expr_to(INT(1), TYPE_INT, resolve, CTX, NULL, NULL) ==
                         ERR_INTERNAL);
  check("chybi navesti",
        gen_cond_jump(BIN(EXPR_LT, INT(1), INT(2)), resolve, CTX, NULL) ==
            ERR_INTERNAL);
  emit_free();
}

static void test_structure(void) {
  emit_init();
  gen_builtins_init();
  gen_expr_init();
  gen_expr_to(INT(5), TYPE_INT, resolve, CTX, "GF@n", NULL);
  gen_expr_to(INT(5), TYPE_DOUBLE, resolve, CTX, "GF@d", NULL);
  gen_expr_to(ADD(ID("n"), DBL(0.5)), TYPE_DOUBLE, resolve, CTX, "GF@d",
              NULL);
  gen_expr_to(ADD(STR("a"), STR("b")), TYPE_STRING, resolve, CTX, "GF@s",
              NULL);
  char *out = flush_to_string();
  check("flush", out != NULL);
  if (out != NULL) {
    check("term se ulozi primo", strstr(out, "MOVE GF@n int@5\n") != NULL);
    check("konverze literalu", strstr(out, "INT2FLOAT GF@d int@5\n") != NULL);
    check("konverze operandu",
          strstr(out, "PUSHS GF@n\nINT2FLOATS\nPUSHS float@0x1p-1\nADDS\n") !=
              NULL);
    check("pomocne promenne definovany jednou",
          count_occurrences(out, "DEFVAR GF@$$e0\n") == 1);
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
  test_types();
  test_errors();
  test_structure();

  printf("test_gen_expr: %d/%d kontrol uspesnych\n", checks - failures,
         checks);
  return failures == 0 ? 0 : 1;
}
