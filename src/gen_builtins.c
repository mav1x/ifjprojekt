/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "gen_builtins.h"
#include "emit.h"
#include "error.h"
#include <stdbool.h>
#include <stdlib.h>

// Pomocne globalni promenne (definuji se jednou v EMIT_SEC_GLOBALS)
#define TMP0 "GF@$$b0"
#define TMP1 "GF@$$b1"
#define TMP2 "GF@$$b2"
#define TMP3 "GF@$$b3"
#define TMP4 "GF@$$b4"
#define TMP5 "GF@$$b5"
#define TMP6 "GF@$$b6"
#define DISCARD "GF@$$bres" // Cil pro zahozeny vysledek

#define UNIT_VALUE "nil@nil"
#define UNIT_STRING "string@()"

#define SUBSTR_LABEL "$$ifj26_subStr"
#define SUBSTR_RUNTIME_ERROR "int@40"

static bool temps_defined = false;
static bool substr_defined = false;

void gen_builtins_init(void) {
  temps_defined = false;
  substr_defined = false;
}

// Docasne prepne do jine sekce a zpet
static EmitSection section_push(EmitSection sec) {
  EmitSection prev = emit_get_section();
  emit_set_section(sec);
  return prev;
}

// Pri prvnim pouziti definuje pomocne promenne
static void ensure_temps(void) {
  if (temps_defined) {
    return;
  }
  EmitSection prev = section_push(EMIT_SEC_GLOBALS);
  const char *temps[] = {TMP0, TMP1, TMP2, TMP3, TMP4, TMP5, TMP6, DISCARD};
  for (size_t i = 0; i < sizeof(temps) / sizeof(temps[0]); i++) {
    emit("DEFVAR %s", temps[i]);
  }
  emit_set_section(prev);
  temps_defined = true;
}

// Vytvori n unikatnich navesti; pri chybe nic nealokuje
static int labels_new(char **labels, size_t n, const char *hint) {
  for (size_t i = 0; i < n; i++) {
    labels[i] = label_new(hint);
    if (labels[i] == NULL) {
      for (size_t j = 0; j < i; j++) {
        free(labels[j]);
      }
      return ERR_INTERNAL;
    }
  }
  return ERR_OK;
}

static void labels_free(char **labels, size_t n) {
  for (size_t i = 0; i < n; i++) {
    free(labels[i]);
  }
}

// print(value: Any): Unit
static int gen_print(const BuiltinArg *v, const char *res) {
  switch (v->type) {
  case TYPE_UNIT:
    emit("WRITE %s", UNIT_STRING);
    break;
  case TYPE_INT:
  case TYPE_DOUBLE:
  case TYPE_STRING:
    emit("WRITE %s", v->op);
    break;
  default: {
    // Typ neznamy: nil (Unit) se vypise jako "()"
    char *l[2];
    if (labels_new(l, 2, "print") != ERR_OK) {
      return ERR_INTERNAL;
    }
    emit("JUMPIFNEQ %s %s %s", l[0], v->op, UNIT_VALUE);
    emit("WRITE %s", UNIT_STRING);
    emit("JUMP %s", l[1]);
    emit("LABEL %s", l[0]);
    emit("WRITE %s", v->op);
    emit("LABEL %s", l[1]);
    labels_free(l, 2);
  }
  }
  emit("MOVE %s %s", res, UNIT_VALUE);
  return ERR_OK;
}

// readLine/readInt/readDouble: READ vraci pri chybe nil, nahradi se vychozi
static int gen_read(const char *type, const char *fallback, const char *res) {
  char *l;
  if (labels_new(&l, 1, "read") != ERR_OK) {
    return ERR_INTERNAL;
  }
  emit("READ %s %s", res, type);
  emit("JUMPIFNEQ %s %s %s", l, res, UNIT_VALUE);
  emit("MOVE %s %s", res, fallback);
  emit("LABEL %s", l);
  free(l);
  return ERR_OK;
}

// toStr(value: Any): String
static int gen_to_str(const BuiltinArg *v, const char *res) {
  switch (v->type) {
  case TYPE_INT:
    emit("INT2STR %s %s", res, v->op);
    return ERR_OK;
  case TYPE_DOUBLE:
    emit("FLOAT2STR %s %s", res, v->op);
    return ERR_OK;
  case TYPE_STRING:
    emit("MOVE %s %s", res, v->op);
    return ERR_OK;
  case TYPE_UNIT:
    emit("MOVE %s %s", res, UNIT_STRING);
    return ERR_OK;
  default:
    break;
  }

  // Typ neznamy: rozhodnuti podle TYPE za behu
  char *l[4]; // int, float, string, konec
  if (labels_new(l, 4, "tostr") != ERR_OK) {
    return ERR_INTERNAL;
  }
  emit("TYPE %s %s", TMP0, v->op);
  emit("JUMPIFEQ %s %s string@int", l[0], TMP0);
  emit("JUMPIFEQ %s %s string@float", l[1], TMP0);
  emit("JUMPIFEQ %s %s string@string", l[2], TMP0);
  emit("MOVE %s %s", res, UNIT_STRING);
  emit("JUMP %s", l[3]);
  emit("LABEL %s", l[0]);
  emit("INT2STR %s %s", res, v->op);
  emit("JUMP %s", l[3]);
  emit("LABEL %s", l[1]);
  emit("FLOAT2STR %s %s", res, v->op);
  emit("JUMP %s", l[3]);
  emit("LABEL %s", l[2]);
  emit("MOVE %s %s", res, v->op);
  emit("LABEL %s", l[3]);
  labels_free(l, 4);
  return ERR_OK;
}

// toInt(value: Double): Int; argument Int se implicitne prevadi na Double
static int gen_to_int(const BuiltinArg *v, const char *res) {
  if (v->type == TYPE_INT) {
    emit("MOVE %s %s", res, v->op); // Int -> Double -> oseknuti = stejna hodnota
    return ERR_OK;
  }
  if (v->type == TYPE_DOUBLE) {
    emit("FLOAT2INT %s %s", res, v->op);
    return ERR_OK;
  }
  char *l[2]; // int, konec
  if (labels_new(l, 2, "toint") != ERR_OK) {
    return ERR_INTERNAL;
  }
  emit("TYPE %s %s", TMP0, v->op);
  emit("JUMPIFEQ %s %s string@int", l[0], TMP0);
  emit("FLOAT2INT %s %s", res, v->op);
  emit("JUMP %s", l[1]);
  emit("LABEL %s", l[0]);
  emit("MOVE %s %s", res, v->op);
  emit("LABEL %s", l[1]);
  labels_free(l, 2);
  return ERR_OK;
}

// ord(value: String, index: Int): Int; mimo rozsah vraci -1
static int gen_ord(const BuiltinArg *s, const BuiltinArg *i, const char *res) {
  char *l[2]; // mimo rozsah, konec
  if (labels_new(l, 2, "ord") != ERR_OK) {
    return ERR_INTERNAL;
  }
  emit("STRLEN %s %s", TMP0, s->op);
  emit("LT %s %s int@0", TMP1, i->op);
  emit("JUMPIFEQ %s %s bool@true", l[0], TMP1);
  emit("LT %s %s %s", TMP1, i->op, TMP0);
  emit("JUMPIFEQ %s %s bool@false", l[0], TMP1);
  emit("STRI2INT %s %s %s", res, s->op, i->op);
  emit("JUMP %s", l[1]);
  emit("LABEL %s", l[0]);
  emit("MOVE %s int@-1", res);
  emit("LABEL %s", l[1]);
  labels_free(l, 2);
  return ERR_OK;
}

// Telo pomocne funkce subStr; argumenty na datovem zasobniku (s, start, end)
static void define_substr(void) {
  if (substr_defined) {
    return;
  }
  // Vlastni sekce: definice muze vzniknout uprostred generovane funkce
  EmitSection prev = section_push(EMIT_SEC_HELPERS);
  emit("LABEL %s", SUBSTR_LABEL);
  emit("POPS %s", TMP2); // end
  emit("POPS %s", TMP1); // start, dale index aktualniho znaku
  emit("POPS %s", TMP0); // retezec
  emit("STRLEN %s %s", TMP3, TMP0);
  // Behova chyba 40: start < 0, end < 0, start > end, start >= len, end > len
  emit("LT %s %s int@0", TMP4, TMP1);
  emit("JUMPIFEQ %s_err %s bool@true", SUBSTR_LABEL, TMP4);
  emit("LT %s %s int@0", TMP4, TMP2);
  emit("JUMPIFEQ %s_err %s bool@true", SUBSTR_LABEL, TMP4);
  emit("GT %s %s %s", TMP4, TMP1, TMP2);
  emit("JUMPIFEQ %s_err %s bool@true", SUBSTR_LABEL, TMP4);
  emit("LT %s %s %s", TMP4, TMP1, TMP3);
  emit("JUMPIFEQ %s_err %s bool@false", SUBSTR_LABEL, TMP4);
  emit("GT %s %s %s", TMP4, TMP2, TMP3);
  emit("JUMPIFEQ %s_err %s bool@true", SUBSTR_LABEL, TMP4);
  // Skladani vysledku po znacich
  emit("MOVE %s string@", TMP5);
  emit("LABEL %s_loop", SUBSTR_LABEL);
  emit("JUMPIFEQ %s_done %s %s", SUBSTR_LABEL, TMP1, TMP2);
  emit("GETCHAR %s %s %s", TMP6, TMP0, TMP1);
  emit("CONCAT %s %s %s", TMP5, TMP5, TMP6);
  emit("ADD %s %s int@1", TMP1, TMP1);
  emit("JUMP %s_loop", SUBSTR_LABEL);
  emit("LABEL %s_done", SUBSTR_LABEL);
  emit("PUSHS %s", TMP5);
  emit("RETURN");
  emit("LABEL %s_err", SUBSTR_LABEL);
  emit("EXIT %s", SUBSTR_RUNTIME_ERROR);
  emit_set_section(prev);
  substr_defined = true;
}

// subStr(value: String, start: Int, end: Int): String
static int gen_sub_str(const BuiltinArg *args, const char *res) {
  define_substr();
  emit("PUSHS %s", args[0].op);
  emit("PUSHS %s", args[1].op);
  emit("PUSHS %s", args[2].op);
  emit("CALL %s", SUBSTR_LABEL);
  emit("POPS %s", res);
  return ERR_OK;
}

int gen_builtin_call(BuiltinId id, const BuiltinArg *args, size_t arg_count,
                     const char *dest) {
  const BuiltinInfo *info = builtin_get(id);
  if (info == NULL || arg_count != info->param_count ||
      (arg_count > 0 && args == NULL)) {
    return ERR_INTERNAL;
  }
  for (size_t i = 0; i < arg_count; i++) {
    if (args[i].op == NULL) {
      return ERR_INTERNAL;
    }
  }
  if (emit_status() != ERR_OK) {
    return ERR_INTERNAL;
  }

  ensure_temps();
  const char *res = dest != NULL ? dest : DISCARD;
  int err = ERR_OK;

  switch (id) {
  case BUILTIN_PRINT:
    err = gen_print(&args[0], res);
    break;
  case BUILTIN_READ_LINE:
    err = gen_read("string", "string@", res);
    break;
  case BUILTIN_READ_INT:
    err = gen_read("int", "int@0", res);
    break;
  case BUILTIN_READ_DOUBLE:
    err = gen_read("float", "float@0x0p+0", res);
    break;
  case BUILTIN_TO_STR:
    err = gen_to_str(&args[0], res);
    break;
  case BUILTIN_TO_INT:
    err = gen_to_int(&args[0], res);
    break;
  case BUILTIN_STR_LENGTH:
    emit("STRLEN %s %s", res, args[0].op);
    break;
  case BUILTIN_SUB_STR:
    err = gen_sub_str(args, res);
    break;
  case BUILTIN_ORD:
    err = gen_ord(&args[0], &args[1], res);
    break;
  case BUILTIN_CHR:
    emit("INT2CHAR %s %s", res, args[0].op); // Mimo 0-127 chyba 58
    break;
  default:
    return ERR_INTERNAL;
  }

  return err != ERR_OK ? err : emit_status();
}
