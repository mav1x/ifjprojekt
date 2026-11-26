/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 * Poznamka: Testy byly generovane pomoci AI.
 */

#include "emit.h"
#include "error.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
static int checks = 0;

// Porovna alokovany retezec s ocekavanym a uvolni ho
static void check_str(const char *what, char *got, const char *expected) {
  checks++;
  if (got == NULL || strcmp(got, expected) != 0) {
    failures++;
    fprintf(stderr, "FAIL %s: ocekavano \"%s\", dostali \"%s\"\n", what,
            expected, got ? got : "(NULL)");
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

static void test_constants(void) {
  check_str("int 0", op_int(0), "int@0");
  check_str("int zaporny", op_int(-5), "int@-5");
  check_str("int max", op_int(INT64_MAX), "int@9223372036854775807");
  check_str("int min", op_int(INT64_MIN), "int@-9223372036854775808");

  check_str("float 1.5", op_float(1.5), "float@0x1.8p+0");
  check_str("float 0", op_float(0.0), "float@0x0p+0");
  check_str("float -2", op_float(-2.0), "float@-0x1p+1");

  check_str("bool true", op_bool(true), "bool@true");
  check_str("bool false", op_bool(false), "bool@false");
  check_str("nil", op_nil(), "nil@nil");

  check_str("var", op_var("LF", "x"), "LF@x");
  check_str("var GF", op_var("GF", "%tmp"), "GF@%tmp");
}

static void test_string_escape(void) {
  check_str("prazdny retezec", op_string(""), "string@");
  check_str("bez escape", op_string("ahoj"), "string@ahoj");
  check_str("mezera", op_string("a b"), "string@a\\032b");
  check_str("novy radek", op_string("x\n"), "string@x\\010");
  check_str("tabulator", op_string("\t"), "string@\\009");
  check_str("mrizka", op_string("#"), "string@\\035");
  check_str("zpetne lomitko", op_string("\\"), "string@\\092");
  check_str("znak 1", op_string("\x01"), "string@\\001");
  check_str("DEL a vyssi", op_string("\x7f\xff"), "string@\\127\\255");
  check_str("tisknutelne", op_string("!\"$@~"), "string@!\"$@~");
  // Priklad ze specifikace IFJcode26
  check_str("priklad ze specifikace",
            op_string("retezec s lomitkem \\ a\nnovym#radkem"),
            "string@retezec\\032s\\032lomitkem\\032\\092\\032a\\010novym"
            "\\035radkem");
}

static void test_labels(void) {
  emit_free(); // vynuluje citac
  check_str("navesti 0", label_new("if_else"), "$$if_else_0");
  check_str("navesti 1", label_new("if_else"), "$$if_else_1");
  check_str("navesti 2", label_new("while"), "$$while_2");
}

// Vypise buffer do docasneho souboru a vrati jeho obsah
static char *flush_to_string(int *err) {
  FILE *f = tmpfile();
  if (f == NULL) {
    *err = ERR_INTERNAL;
    return NULL;
  }
  *err = emit_flush(f);
  long size = ftell(f);
  rewind(f);
  char *buf = (char *)malloc((size_t)(size > 0 ? size : 0) + 1);
  if (buf != NULL) {
    size_t n = fread(buf, 1, (size_t)(size > 0 ? size : 0), f);
    buf[n] = '\0';
  }
  fclose(f);
  return buf;
}

static void test_emit_sections(void) {
  int err;
  check("emit_init", emit_init() == ERR_OK);
  check("vychozi sekce MAIN", emit_get_section() == EMIT_SEC_MAIN);

  emit("CALL %s", "$$main");
  emit_set_section(EMIT_SEC_FUNCS);
  emit("LABEL %s", "$$helper");
  emit("RETURN");
  emit_set_section(EMIT_SEC_GLOBALS);
  emit("DEFVAR %s", "GF@$$tmp");
  emit_set_section(EMIT_SEC_MAIN);
  emit("EXIT %s", "int@0");
  check("emit_status OK", emit_status() == ERR_OK);

  char *out = flush_to_string(&err);
  check("emit_flush OK", err == ERR_OK);
  check_str("poradi sekci", out,
            ".IFJcode26\n"
            "DEFVAR GF@$$tmp\n"
            "CALL $$main\n"
            "EXIT int@0\n"
            "LABEL $$helper\n"
            "RETURN\n");
  emit_free();
}

static void test_emit_large(void) {
  int err;
  emit_init();
  // Prekroci pocatecni kapacitu bufferu (test realokace)
  for (int i = 0; i < 5000; i++) {
    emit("PUSHS int@%d", i);
  }
  check("velky vystup bez chyby", emit_status() == ERR_OK);
  char *out = flush_to_string(&err);
  check("velky vystup flush", err == ERR_OK && out != NULL &&
                                  strstr(out, "PUSHS int@4999\n") != NULL);
  free(out);
  emit_free();
}

static void test_emit_without_init(void) {
  emit_free();
  check("emit bez init selze", emit("RETURN") == ERR_INTERNAL);
  check("flush bez init selze", emit_flush(stdout) == ERR_INTERNAL);
}

int main(void) {
  test_constants();
  test_string_escape();
  test_labels();
  test_emit_sections();
  test_emit_large();
  test_emit_without_init();

  printf("test_emit: %d/%d kontrol uspesnych\n", checks - failures, checks);
  return failures == 0 ? 0 : 1;
}
