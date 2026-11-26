/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 * Poznamka: Testy byly generovane pomoci AI.
 */

#include "emit.h"
#include "error.h"
#include "gen_builtin_node.h"
#include "gen_builtins.h"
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

// Rucne sestavene uzly AST (bez psa.c)
#define INT(v) (&(ExprNode){.type = EXPR_INT, .value.int_val = (v)})
#define DBL(v) (&(ExprNode){.type = EXPR_DOUBLE, .value.double_val = (v)})
#define STR(v) (&(ExprNode){.type = EXPR_STRING, .value.str_val = (char *)(v)})
#define UNIT() (&(ExprNode){.type = EXPR_UNIT})
#define ID(v) (&(ExprNode){.type = EXPR_ID, .value.str_val = (char *)(v)})
#define SUB(l, r) (&(ExprNode){.type = EXPR_SUB, .left = (l), .right = (r)})
#define NEG(v) SUB(INT(0), v) // Unarni minus z PSA
#define ARGS(...) (ExprNode *[]){__VA_ARGS__}
#define NARGS(...) (sizeof(ARGS(__VA_ARGS__)) / sizeof(ExprNode *))

// Promenne testovacich programu; TYPE_UNKNOWN = typ neznamy
typedef struct {
  const char *name;
  const char *op;
  DataType type;
} Var;

static const Var vars[] = {
    {"n", "GF@n", TYPE_INT},    {"s", "GF@s", TYPE_STRING},
    {"r", "GF@r", TYPE_UNKNOWN},    {"d", "GF@d", TYPE_UNKNOWN},
    {"u", "GF@u", TYPE_UNKNOWN},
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

static int call_node(const char *dest, const char *name, ExprNode **args,
                     size_t n) {
  ExprNode call = {.type = EXPR_CALL, .value.str_val = (char *)name};
  call.args = args;
  call.arg_count = n;
  return gen_builtin_node(&call, resolve, (void *)vars, dest);
}

static void note(int err) {
  if (err != ERR_OK && gen_err == ERR_OK) {
    gen_err = err;
  }
}

#define CALL0(dest, name) note(call_node(dest, name, NULL, 0))
#define CALL(dest, name, ...)                                                  \
  note(call_node(dest, name, ARGS(__VA_ARGS__), NARGS(__VA_ARGS__)))
#define TRY(dest, name, ...)                                                   \
  call_node(dest, name, ARGS(__VA_ARGS__), NARGS(__VA_ARGS__))

static void sep(void) { CALL(NULL, "print", STR("|")); }

// Scenare testovacich programu

static void build_literals(void) {
  CALL(NULL, "print", INT(42));
  CALL(NULL, "print", STR("ahoj\n"));
  CALL(NULL, "print", UNIT());
  CALL("GF@s", "toStr", DBL(2.5));
  CALL(NULL, "print", ID("s"));
  sep();
  CALL("GF@r", "strLength", STR("abc"));
  CALL(NULL, "print", ID("r"));
  sep();
  CALL("GF@s", "subStr", STR("ahoj"), INT(1), INT(3));
  CALL(NULL, "print", ID("s"));
  sep();
  CALL("GF@r", "ord", STR("abc"), INT(1));
  CALL(NULL, "print", ID("r"));
  sep();
  CALL("GF@s", "chr", INT(65));
  CALL(NULL, "print", ID("s"));
  sep();
  CALL("GF@r", "toInt", DBL(3.7));
  CALL(NULL, "print", ID("r"));
  sep();
  CALL("GF@r", "toInt", INT(5)); // Int -> Double
  CALL(NULL, "print", ID("r"));
  sep();
  CALL("GF@r", "ord", STR("abc"), NEG(INT(1)));
  CALL(NULL, "print", ID("r"));
  sep();
  CALL("GF@r", "toInt", NEG(DBL(2.5)));
  CALL(NULL, "print", ID("r"));
  sep();
  CALL(NULL, "print", NEG(INT(7)));
}

static void build_vars(void) {
  emit("MOVE GF@n int@7");
  emit("MOVE GF@d float@0x1.4p+0");
  emit("MOVE GF@u nil@nil");
  emit("MOVE GF@s string@abc");
  CALL(NULL, "print", ID("n"));
  sep();
  CALL("GF@r", "toStr", ID("d"));
  CALL(NULL, "print", ID("r"));
  sep();
  CALL(NULL, "print", ID("u"));
  sep();
  CALL("GF@r", "toStr", ID("u"));
  CALL(NULL, "print", ID("r"));
  sep();
  CALL("GF@r", "strLength", ID("s"));
  CALL(NULL, "print", ID("r"));
  sep();
  CALL("GF@r", "ord", ID("s"), INT(2));
  CALL(NULL, "print", ID("r"));
}

static void build_read(void) {
  CALL0("GF@n", "readInt");
  CALL(NULL, "print", ID("n"));
  CALL0("GF@s", "readLine");
  CALL(NULL, "print", ID("s"));
  CALL0(NULL, "readLine"); // EOF, vysledek se zahodi
  sep();
}

static void build_sub_str_error(void) {
  CALL("GF@s", "subStr", STR("ab"), INT(1), INT(5));
}

typedef struct {
  const char *name;
  void (*build)(void);
  const char *input;  // NULL = prazdny vstup
  const char *output; // NULL = vystup se nekontroluje
  int rc;             // Ocekavany navratovy kod interpretu
} Scenario;

static const Scenario scenarios[] = {
    {"node_literals", build_literals, NULL,
     "42ahoj\n()2.50|3|ho|98|A|3|5|-1|-2|-7", 0},
    {"node_vars", build_vars, NULL, "7|1.25|()|()|3|99", 0},
    {"node_read", build_read, "5\nahoj\n", "5ahoj\n|", 0},
    {"node_sub_str_error", build_sub_str_error, NULL, "", 40},
};

#define SCENARIO_COUNT (sizeof(scenarios) / sizeof(scenarios[0]))

static int build_program(const Scenario *sc) {
  if (emit_init() != ERR_OK) {
    return ERR_INTERNAL;
  }
  gen_builtins_init();
  gen_err = ERR_OK;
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

static void test_scenarios_build(void) {
  for (size_t i = 0; i < SCENARIO_COUNT; i++) {
    char what[96];
    snprintf(what, sizeof(what), "generovani scenare %s", scenarios[i].name);
    check(what, build_program(&scenarios[i]) == ERR_OK);
    emit_free();
  }
}

static void test_is_builtin(void) {
  ExprNode print = {.type = EXPR_CALL, .value.str_val = "print"};
  ExprNode user = {.type = EXPR_CALL, .value.str_val = "factorial"};
  check("print je vestavena", is_builtin_call(&print));
  check("factorial neni vestavena", !is_builtin_call(&user));
  check("promenna neni volani", !is_builtin_call(ID("print")));
  check("NULL", !is_builtin_call(NULL));
}

static void test_errors(void) {
  emit_init();
  gen_builtins_init();
  check("nedefinovana funkce",
        call_node(NULL, "foo", NULL, 0) == ERR_SEM_DEF);
  check("chybi argument", call_node(NULL, "print", NULL, 0) == ERR_SEM_PARAM);
  check("argument navic", TRY(NULL, "readInt", INT(1)) == ERR_SEM_PARAM);
  check("strLength(Int)", TRY(NULL, "strLength", INT(5)) == ERR_SEM_PARAM);
  check("toInt(String)", TRY(NULL, "toInt", STR("1")) == ERR_SEM_PARAM);
  check("chr(Double)", TRY(NULL, "chr", DBL(1.0)) == ERR_SEM_PARAM);
  check("ord(Int, Int)", TRY(NULL, "ord", INT(1), INT(2)) == ERR_SEM_PARAM);
  check("subStr s promennou String na miste Int",
        TRY(NULL, "subStr", STR("ab"), ID("s"), INT(1)) == ERR_SEM_PARAM);
  check("strLength(Unit)", TRY(NULL, "strLength", UNIT()) == ERR_SEM_PARAM);
  check("nedefinovana promenna",
        TRY(NULL, "print", ID("nic")) == ERR_SEM_DEF);

  ExprNode add = {.type = EXPR_ADD, .left = INT(1), .right = INT(2)};
  ExprNode inner = {.type = EXPR_CALL, .value.str_val = "readInt"};
  check("vyraz jako argument", TRY(NULL, "print", &add) == ERR_SYNTAX);
  check("vnorene volani", TRY(NULL, "print", &inner) == ERR_SYNTAX);
  check("odcitani neni term", TRY(NULL, "print", SUB(INT(1), INT(2))) ==
                                  ERR_SYNTAX);
  check("0 - promenna neni term", TRY(NULL, "print", SUB(INT(0), ID("n"))) ==
                                      ERR_SYNTAX);
  check("chr(-1.5)", TRY(NULL, "chr", NEG(DBL(1.5))) == ERR_SEM_PARAM);

  check("uzel NULL", gen_builtin_node(NULL, resolve, NULL, NULL) ==
                         ERR_INTERNAL);
  check("neni volani",
        gen_builtin_node(INT(1), resolve, NULL, NULL) == ERR_INTERNAL);
  check("chybi resolver",
        gen_builtin_node(&(ExprNode){.type = EXPR_CALL,
                                     .value.str_val = "print",
                                     .args = ARGS(ID("n")),
                                     .arg_count = 1},
                         NULL, NULL, NULL) == ERR_INTERNAL);

  // Pri chybe se nic nevygeneruje
  char *out = flush_to_string();
  check("pri chybe zadny kod",
        out != NULL && strcmp(out, ".IFJcode26\n") == 0);
  free(out);
  emit_free();
}

static void test_unknown_type_accepted(void) {
  emit_init();
  gen_builtins_init();
  check("strLength(promenna neznameho typu)",
        TRY("GF@r", "strLength", ID("d")) == ERR_OK);
  check("subStr s promennymi",
        TRY("GF@s", "subStr", ID("s"), ID("n"), ID("r")) == ERR_OK);
  check("toInt(Int promenna)", TRY("GF@r", "toInt", ID("n")) == ERR_OK);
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
    if (err == ERR_OK && sc->input != NULL) {
      err = write_file(dir, sc->name, ".in", sc->input);
    }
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
  test_is_builtin();
  test_errors();
  test_unknown_type_accepted();

  printf("test_gen_builtin_node: %d/%d kontrol uspesnych\n",
         checks - failures, checks);
  return failures == 0 ? 0 : 1;
}
