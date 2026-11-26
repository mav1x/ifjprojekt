/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 * Poznamka: Testy byly generovane pomoci AI.
 */

#include "builtins.h"
#include "emit.h"
#include "error.h"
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

// Zkratky pro volani generatoru
static void note(int err) {
  if (err != ERR_OK && gen_err == ERR_OK) {
    gen_err = err;
  }
}

static void call0(BuiltinId id, const char *dest) {
  note(gen_builtin_call(id, NULL, 0, dest));
}

static void call1(BuiltinId id, const char *dest, const char *op,
                  DataType t) {
  BuiltinArg a[] = {{op, t}};
  note(gen_builtin_call(id, a, 1, dest));
}

static void call2(BuiltinId id, const char *dest, const char *op1,
                  const char *op2) {
  BuiltinArg a[] = {{op1, TYPE_STRING}, {op2, TYPE_INT}};
  note(gen_builtin_call(id, a, 2, dest));
}

static void call3(BuiltinId id, const char *dest, const char *op1,
                  const char *op2, const char *op3) {
  BuiltinArg a[] = {{op1, TYPE_STRING}, {op2, TYPE_INT}, {op3, TYPE_INT}};
  note(gen_builtin_call(id, a, 3, dest));
}

static void print_op(const char *op, DataType t) {
  call1(BUILTIN_PRINT, NULL, op, t);
}

static void print_str(const char *s) {
  char *op = op_string(s);
  if (op == NULL) {
    note(ERR_INTERNAL);
    return;
  }
  print_op(op, TYPE_STRING);
  free(op);
}

static void sep(void) { print_str("|"); }

// Operand float@ z hodnoty double (alokovany)
static char *flt(double v) {
  char *op = op_float(v);
  if (op == NULL) {
    note(ERR_INTERNAL);
  }
  return op;
}

// Scenare testovacich programu

static void build_print(void) {
  print_op("int@42", TYPE_INT);
  print_str("ahoj\n");
  print_op("float@0x1.8p+0", TYPE_DOUBLE);
  print_op("nil@nil", TYPE_UNIT);
  print_op("nil@nil", TYPE_UNKNOWN);
  print_op("int@7", TYPE_UNKNOWN);
  print_op("float@0x1.8p+0", TYPE_UNKNOWN);
  print_str("x y#\\");
  call1(BUILTIN_PRINT, "GF@r", "int@1", TYPE_INT); // vysledek je ()
  print_op("GF@r", TYPE_UNIT);
  print_op("GF@r", TYPE_UNKNOWN);
}

static void build_read(void) {
  call0(BUILTIN_READ_INT, "GF@r");
  print_op("GF@r", TYPE_INT);
  sep();
  call0(BUILTIN_READ_LINE, "GF@s");
  print_op("GF@s", TYPE_STRING);
  sep();
  call0(BUILTIN_READ_DOUBLE, "GF@r");
  call1(BUILTIN_TO_STR, "GF@s", "GF@r", TYPE_DOUBLE);
  print_op("GF@s", TYPE_STRING);
  sep();
  call0(BUILTIN_READ_INT, "GF@r"); // chybny format -> 0
  print_op("GF@r", TYPE_INT);
  sep();
  call0(BUILTIN_READ_LINE, "GF@s"); // EOF -> ""
  print_op("GF@s", TYPE_STRING);
  sep();
  call0(BUILTIN_READ_INT, "GF@r"); // EOF -> 0
  print_op("GF@r", TYPE_INT);
  sep();
  call0(BUILTIN_READ_DOUBLE, "GF@r"); // EOF -> 0.0
  call1(BUILTIN_TO_STR, "GF@s", "GF@r", TYPE_DOUBLE);
  print_op("GF@s", TYPE_STRING);
  call0(BUILTIN_READ_LINE, NULL);
}

static void build_to_str(void) {
  char *two = flt(2.0);
  char *quarter = flt(1.25);
  call1(BUILTIN_TO_STR, "GF@s", "int@-5", TYPE_INT);
  print_op("GF@s", TYPE_STRING);
  sep();
  call1(BUILTIN_TO_STR, "GF@s", two ? two : "nil@nil", TYPE_DOUBLE);
  print_op("GF@s", TYPE_STRING);
  sep();
  call1(BUILTIN_TO_STR, "GF@s", "string@ab", TYPE_STRING);
  print_op("GF@s", TYPE_STRING);
  sep();
  call1(BUILTIN_TO_STR, "GF@s", "nil@nil", TYPE_UNIT);
  print_op("GF@s", TYPE_STRING);
  sep();
  emit("MOVE GF@i int@7");
  call1(BUILTIN_TO_STR, "GF@s", "GF@i", TYPE_UNKNOWN);
  print_op("GF@s", TYPE_STRING);
  sep();
  emit("MOVE GF@r %s", quarter ? quarter : "nil@nil");
  call1(BUILTIN_TO_STR, "GF@s", "GF@r", TYPE_UNKNOWN);
  print_op("GF@s", TYPE_STRING);
  sep();
  call1(BUILTIN_TO_STR, "GF@s", "nil@nil", TYPE_UNKNOWN);
  print_op("GF@s", TYPE_STRING);
  sep();
  emit("MOVE GF@s int@3"); // cil je zaroven argument
  call1(BUILTIN_TO_STR, "GF@s", "GF@s", TYPE_UNKNOWN);
  print_op("GF@s", TYPE_STRING);
  free(two);
  free(quarter);
}

static void build_to_int(void) {
  char *pos = flt(3.99);
  char *neg = flt(-3.99);
  char *half = flt(2.5);
  call1(BUILTIN_TO_INT, "GF@r", pos ? pos : "nil@nil", TYPE_DOUBLE);
  print_op("GF@r", TYPE_INT);
  sep();
  call1(BUILTIN_TO_INT, "GF@r", neg ? neg : "nil@nil", TYPE_DOUBLE);
  print_op("GF@r", TYPE_INT);
  sep();
  call1(BUILTIN_TO_INT, "GF@r", "int@5", TYPE_INT);
  print_op("GF@r", TYPE_INT);
  sep();
  emit("MOVE GF@i int@6");
  call1(BUILTIN_TO_INT, "GF@r", "GF@i", TYPE_UNKNOWN);
  print_op("GF@r", TYPE_INT);
  sep();
  emit("MOVE GF@r %s", half ? half : "nil@nil");
  call1(BUILTIN_TO_INT, "GF@r", "GF@r", TYPE_UNKNOWN);
  print_op("GF@r", TYPE_INT);
  free(pos);
  free(neg);
  free(half);
}

static void build_str_length(void) {
  call1(BUILTIN_STR_LENGTH, "GF@r", "string@", TYPE_STRING);
  print_op("GF@r", TYPE_INT);
  sep();
  call1(BUILTIN_STR_LENGTH, "GF@r", "string@ahoj", TYPE_STRING);
  print_op("GF@r", TYPE_INT);
  sep();
  call1(BUILTIN_STR_LENGTH, "GF@r", "string@a\\010b", TYPE_STRING);
  print_op("GF@r", TYPE_INT);
}

static void build_ord(void) {
  call2(BUILTIN_ORD, "GF@r", "string@abc", "int@0");
  print_op("GF@r", TYPE_INT);
  sep();
  call2(BUILTIN_ORD, "GF@r", "string@abc", "int@2");
  print_op("GF@r", TYPE_INT);
  sep();
  call2(BUILTIN_ORD, "GF@r", "string@abc", "int@3");
  print_op("GF@r", TYPE_INT);
  sep();
  call2(BUILTIN_ORD, "GF@r", "string@abc", "int@-1");
  print_op("GF@r", TYPE_INT);
  sep();
  call2(BUILTIN_ORD, "GF@r", "string@", "int@0");
  print_op("GF@r", TYPE_INT);
  sep();
  emit("MOVE GF@i int@1"); // cil je zaroven argument
  call2(BUILTIN_ORD, "GF@i", "string@abc", "GF@i");
  print_op("GF@i", TYPE_INT);
}

static void build_chr(void) {
  call1(BUILTIN_CHR, "GF@s", "int@65", TYPE_INT);
  print_op("GF@s", TYPE_STRING);
  sep();
  call1(BUILTIN_CHR, "GF@s", "int@97", TYPE_INT);
  print_op("GF@s", TYPE_STRING);
  sep();
  call1(BUILTIN_CHR, "GF@s", "int@10", TYPE_INT);
  print_op("GF@s", TYPE_STRING);
  sep();
  call1(BUILTIN_CHR, "GF@s", "int@32", TYPE_INT);
  print_op("GF@s", TYPE_STRING);
}

static void build_chr_128(void) {
  call1(BUILTIN_CHR, "GF@s", "int@128", TYPE_INT);
}

static void build_chr_negative(void) {
  call1(BUILTIN_CHR, "GF@s", "int@-1", TYPE_INT);
}

static void build_sub_str(void) {
  call3(BUILTIN_SUB_STR, "GF@s", "string@ahoj", "int@1", "int@3");
  print_op("GF@s", TYPE_STRING);
  sep();
  call3(BUILTIN_SUB_STR, "GF@s", "string@ahoj", "int@0", "int@4");
  print_op("GF@s", TYPE_STRING);
  sep();
  call3(BUILTIN_SUB_STR, "GF@s", "string@ahoj", "int@2", "int@2");
  print_op("GF@s", TYPE_STRING);
  sep();
  call3(BUILTIN_SUB_STR, "GF@s", "string@ahoj", "int@3", "int@4");
  print_op("GF@s", TYPE_STRING);
  sep();
  emit("MOVE GF@s string@ahoj"); // cil je zaroven argument
  call3(BUILTIN_SUB_STR, "GF@s", "GF@s", "int@0", "int@2");
  print_op("GF@s", TYPE_STRING);
}

static void build_sub_str_start_negative(void) {
  call3(BUILTIN_SUB_STR, "GF@s", "string@ahoj", "int@-1", "int@2");
}

static void build_sub_str_end_negative(void) {
  call3(BUILTIN_SUB_STR, "GF@s", "string@ahoj", "int@0", "int@-1");
}

static void build_sub_str_start_gt_end(void) {
  call3(BUILTIN_SUB_STR, "GF@s", "string@ahoj", "int@3", "int@1");
}

static void build_sub_str_start_eq_len(void) {
  call3(BUILTIN_SUB_STR, "GF@s", "string@ahoj", "int@4", "int@4");
}

static void build_sub_str_end_gt_len(void) {
  call3(BUILTIN_SUB_STR, "GF@s", "string@ahoj", "int@0", "int@5");
}

static void build_sub_str_empty(void) {
  call3(BUILTIN_SUB_STR, "GF@s", "string@", "int@0", "int@0");
}

// Volani v cyklu: pomocne promenne se nesmi definovat opakovane
static void build_loop(void) {
  emit("MOVE GF@i int@0");
  emit("LABEL $$t_loop");
  emit("JUMPIFEQ $$t_end GF@i int@3");
  call2(BUILTIN_ORD, "GF@r", "string@abc", "GF@i");
  call1(BUILTIN_TO_STR, "GF@s", "GF@r", TYPE_UNKNOWN);
  print_op("GF@s", TYPE_STRING);
  call3(BUILTIN_SUB_STR, "GF@s", "string@abc", "GF@i", "int@3");
  print_op("GF@s", TYPE_STRING);
  emit("ADD GF@i GF@i int@1");
  emit("JUMP $$t_loop");
  emit("LABEL $$t_end");
}

// Zahozeny vysledek (dest == NULL)
static void build_discard(void) {
  call1(BUILTIN_STR_LENGTH, NULL, "string@abc", TYPE_STRING);
  call2(BUILTIN_ORD, NULL, "string@abc", "int@1");
  call1(BUILTIN_TO_STR, NULL, "int@1", TYPE_UNKNOWN);
  call1(BUILTIN_TO_INT, NULL, "float@0x1p+0", TYPE_DOUBLE);
  call3(BUILTIN_SUB_STR, NULL, "string@abc", "int@0", "int@1");
  call1(BUILTIN_CHR, NULL, "int@65", TYPE_INT);
  print_str("ok");
}

typedef struct {
  const char *name;
  void (*build)(void);
  const char *input;  // NULL = prazdny vstup
  const char *output; // NULL = vystup se nekontroluje
  int rc;             // Ocekavany navratovy kod interpretu
} Scenario;

static const Scenario scenarios[] = {
    {"print", build_print, NULL, "42ahoj\n0x1.8p+0()()70x1.8p+0x y#\\1()()",
     0},
    {"read", build_read, "12\nabc\n3.5\nx\n", "12|abc\n|3.50|0||0|0.00", 0},
    {"to_str", build_to_str, NULL, "-5|2.00|ab|()|7|1.25|()|3", 0},
    {"to_int", build_to_int, NULL, "3|-3|5|6|2", 0},
    {"str_length", build_str_length, NULL, "0|4|3", 0},
    {"ord", build_ord, NULL, "97|99|-1|-1|-1|98", 0},
    {"chr", build_chr, NULL, "A|a|\n| ", 0},
    {"chr_128", build_chr_128, NULL, NULL, 58},
    {"chr_negative", build_chr_negative, NULL, NULL, 58},
    {"sub_str", build_sub_str, NULL, "ho|ahoj||j|ah", 0},
    {"sub_str_start_negative", build_sub_str_start_negative, NULL, "", 40},
    {"sub_str_end_negative", build_sub_str_end_negative, NULL, "", 40},
    {"sub_str_start_gt_end", build_sub_str_start_gt_end, NULL, "", 40},
    {"sub_str_start_eq_len", build_sub_str_start_eq_len, NULL, "", 40},
    {"sub_str_end_gt_len", build_sub_str_end_gt_len, NULL, "", 40},
    {"sub_str_empty", build_sub_str_empty, NULL, "", 40},
    {"loop", build_loop, NULL, "97abc98bc99c", 0},
    {"discard", build_discard, NULL, "ok", 0},
};

#define SCENARIO_COUNT (sizeof(scenarios) / sizeof(scenarios[0]))

// Vygeneruje cely program scenare do bufferu emit
static int build_program(const Scenario *sc) {
  if (emit_init() != ERR_OK) {
    return ERR_INTERNAL;
  }
  gen_builtins_init();
  gen_err = ERR_OK;
  emit("DEFVAR GF@r");
  emit("DEFVAR GF@s");
  emit("DEFVAR GF@i");
  sc->build();
  emit("EXIT int@0"); // Nesmi propadnout do pomocnych funkci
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

static void test_structure(void) {
  // Program s vice volanimi vsech druhu
  const Scenario all = {"all", build_loop, NULL, NULL, 0};
  check("build", build_program(&all) == ERR_OK);
  build_sub_str();
  build_to_str();
  char *out = flush_to_string();
  check("flush", out != NULL);
  if (out != NULL) {
    check("pomocne promenne definovany jednou",
          count_occurrences(out, "DEFVAR GF@$$b0\n") == 1);
    check("telo subStr jednou",
          count_occurrences(out, "LABEL $$ifj26_subStr\n") == 1);
    check("globalni definice pred hlavnim kodem",
          strstr(out, "DEFVAR GF@$$b0") < strstr(out, "DEFVAR GF@r"));
    check("pomocna funkce za hlavnim kodem",
          strstr(out, "EXIT int@0") < strstr(out, "LABEL $$ifj26_subStr"));
  }
  free(out);
  emit_free();
}

static void test_invalid_calls(void) {
  emit_init();
  gen_builtins_init();
  BuiltinArg two[] = {{"string@a", TYPE_STRING}, {"int@0", TYPE_INT}};
  BuiltinArg null_op[] = {{NULL, TYPE_INT}};
  check("spatny pocet argumentu",
        gen_builtin_call(BUILTIN_SUB_STR, two, 2, "GF@x") == ERR_INTERNAL);
  check("argumenty NULL",
        gen_builtin_call(BUILTIN_CHR, NULL, 1, "GF@x") == ERR_INTERNAL);
  check("operand NULL",
        gen_builtin_call(BUILTIN_CHR, null_op, 1, "GF@x") == ERR_INTERNAL);
  check("neplatne id",
        gen_builtin_call(BUILTIN_COUNT, NULL, 0, "GF@x") == ERR_INTERNAL);
  emit_free();
  check("bez emit_init",
        gen_builtin_call(BUILTIN_READ_INT, NULL, 0, "GF@x") == ERR_INTERNAL);
}

// Zapise retezec do souboru dir/name.ext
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
  test_structure();
  test_invalid_calls();

  printf("test_gen_builtins: %d/%d kontrol uspesnych\n", checks - failures,
         checks);
  return failures == 0 ? 0 : 1;
}
