/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "codegen.h"
#include "builtins.h"
#include "emit.h"
#include "error.h"
#include "gen_builtins.h"
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RETVAL "%retval"
#define MAX_PARAMS 256 // Argumentu jednoho volani

typedef struct {
  const IrProgram *prog;
  bool in_func;         // Uvnitr funkce (LF), jinak start programu (GF)
  const IrOperand *params[MAX_PARAMS]; // Cekajici IR_PARAM pred volanim
  DataType param_types[MAX_PARAMS];
  size_t param_count;
  IrOp last_op;         // Posledni prelozena instrukce
} Codegen;

static char *fmt(const char *format, ...) EMIT_PRINTF_FMT(1, 2);

// Alokovany retezec podle formatu
static char *fmt(const char *format, ...) {
  va_list ap;
  va_start(ap, format);
  int len = vsnprintf(NULL, 0, format, ap);
  va_end(ap);
  if (len < 0) {
    return NULL;
  }
  char *s = (char *)malloc((size_t)len + 1);
  if (s != NULL) {
    va_start(ap, format);
    vsnprintf(s, (size_t)len + 1, format, ap);
    va_end(ap);
  }
  return s;
}

// Operand IFJcode26 (alokovany); promenne v LF uvnitr funkce, jinak v GF
static char *operand(const Codegen *c, const IrOperand *o) {
  const char *frame = c->in_func ? "LF" : "GF";
  switch (o->kind) {
  case IR_OPD_VAR:
    return fmt("%s@%s", frame, o->val.s);
  case IR_OPD_TEMP:
    return fmt("%s@%%t%" PRId64, frame, o->val.i);
  case IR_OPD_INT:
    return op_int(o->val.i);
  case IR_OPD_DOUBLE:
    return op_float(o->val.d);
  case IR_OPD_STRING:
    return op_string(o->val.s);
  case IR_OPD_BOOL:
    return op_bool(o->val.b);
  case IR_OPD_NIL:
    return op_nil();
  case IR_OPD_LABEL:
    return fmt("$$L%" PRId64, o->val.i);
  case IR_OPD_FUNC:
    return fmt("$$f_%s", o->val.s);
  default:
    return NULL;
  }
}

// Staticky typ konstanty; u promenne typ z IR_PARAM
static DataType operand_type(const IrOperand *o, DataType declared) {
  switch (o->kind) {
  case IR_OPD_INT:
    return TYPE_INT;
  case IR_OPD_DOUBLE:
    return TYPE_DOUBLE;
  case IR_OPD_STRING:
    return TYPE_STRING;
  case IR_OPD_NIL:
    return TYPE_UNIT;
  case IR_OPD_BOOL:
    return TYPE_BOOL;
  default:
    return declared;
  }
}

// Vypise instrukci s 1 az 3 operandy IR (NULL = operand chybi)
static int emit_instr(const Codegen *c, const char *name, const IrOperand *x,
                      const IrOperand *y, const IrOperand *z) {
  const IrOperand *in[3] = {x, y, z};
  char *ops[3] = {NULL, NULL, NULL};
  int err = ERR_OK;
  for (int i = 0; i < 3 && err == ERR_OK; i++) {
    if (in[i] != NULL) {
      ops[i] = operand(c, in[i]);
      if (ops[i] == NULL) {
        err = ERR_INTERNAL;
      }
    }
  }
  if (err == ERR_OK) {
    emit("%s%s%s%s%s%s%s", name, ops[0] ? " " : "", ops[0] ? ops[0] : "",
         ops[1] ? " " : "", ops[1] ? ops[1] : "", ops[2] ? " " : "",
         ops[2] ? ops[2] : "");
  }
  for (int i = 0; i < 3; i++) {
    free(ops[i]);
  }
  return err;
}

// Prida jmeno do seznamu, pokud v nem jeste neni
static int add_unique(char ***names, size_t *count, const char *name) {
  for (size_t i = 0; i < *count; i++) {
    if (strcmp((*names)[i], name) == 0) {
      return ERR_OK;
    }
  }
  char **tmp = (char **)realloc(*names, (*count + 1) * sizeof(char *));
  if (tmp == NULL) {
    return ERR_INTERNAL;
  }
  *names = tmp;
  (*names)[*count] = fmt("%s", name);
  return (*names)[(*count)++] != NULL ? ERR_OK : ERR_INTERNAL;
}

static bool reads_a1(IrOp op) {
  return op != IR_LABEL && op != IR_JUMP && op != IR_FUNC_BEGIN &&
         op != IR_CALL && op != IR_CALL_BUILTIN && op != IR_NOP;
}

static bool reads_a2(IrOp op) {
  return op != IR_CALL && op != IR_CALL_BUILTIN && op != IR_NOP &&
         op != IR_PARAM && op != IR_FUNC_BEGIN;
}

// DEFVAR vsech promennych useku <from, to): lokalni promenne z IR_DEFVAR
// a vsechny pouzite docasne promenne. V cyklu by se DEFVAR opakoval
// (chyba 52), proto se definuji predem.
static int define_vars(Codegen *c, size_t from, size_t to) {
  const IrProgram *p = c->prog;
  char **vars = NULL;
  size_t var_count = 0;
  bool *temps = (bool *)calloc((size_t)p->temp_count + 1, sizeof(bool));
  int err = temps != NULL ? ERR_OK : ERR_INTERNAL;

  for (size_t i = from; i < to && err == ERR_OK; i++) {
    const IrInstr *in = &p->code[i];
    if (in->op == IR_DEFVAR && in->res.kind == IR_OPD_VAR) {
      err = add_unique(&vars, &var_count, in->res.val.s);
    }
    const IrOperand *slots[3] = {&in->res, reads_a1(in->op) ? &in->a1 : NULL,
                                 reads_a2(in->op) ? &in->a2 : NULL};
    for (int k = 0; k < 3; k++) {
      if (slots[k] != NULL && slots[k]->kind == IR_OPD_TEMP &&
          slots[k]->val.i >= 0 && slots[k]->val.i <= p->temp_count) {
        temps[slots[k]->val.i] = true;
      }
    }
  }

  for (size_t i = 0; i < var_count && err == ERR_OK; i++) {
    IrOperand v = ir_var(vars[i]);
    err = emit_instr(c, "DEFVAR", &v, NULL, NULL);
  }
  for (int64_t id = 0; id <= p->temp_count && err == ERR_OK; id++) {
    if (temps[id]) {
      IrOperand t = {.kind = IR_OPD_TEMP, .val.i = id};
      err = emit_instr(c, "DEFVAR", &t, NULL, NULL);
    }
  }

  for (size_t i = 0; i < var_count; i++) {
    free(vars[i]);
  }
  free(vars);
  free(temps);
  return err;
}

// Volani uzivatelske funkce: argumenty do TF@%1..n, vysledek z TF@%retval
static int gen_call(Codegen *c, const IrInstr *in) {
  size_t argc = (size_t)in->a2.val.i;
  if (argc != c->param_count) {
    return ERR_INTERNAL;
  }
  emit("CREATEFRAME");
  int err = ERR_OK;
  for (size_t i = 0; i < argc && err == ERR_OK; i++) {
    char *arg = operand(c, c->params[i]);
    if (arg == NULL) {
      err = ERR_INTERNAL;
      break;
    }
    emit("DEFVAR TF@%%%zu", i + 1);
    emit("MOVE TF@%%%zu %s", i + 1, arg);
    free(arg);
  }
  if (err == ERR_OK) {
    err = emit_instr(c, "CALL", &in->a1, NULL, NULL);
  }
  if (err == ERR_OK && in->res.kind != IR_OPD_NONE) {
    char *dest = operand(c, &in->res);
    if (dest == NULL) {
      return ERR_INTERNAL;
    }
    emit("MOVE %s TF@%s", dest, RETVAL);
    free(dest);
  }
  c->param_count = 0;
  return err;
}

// Vestavena funkce se prelozi primo na instrukce (gen_builtins)
static int gen_call_builtin(Codegen *c, const IrInstr *in) {
  size_t argc = (size_t)in->a2.val.i;
  if (argc != c->param_count || argc > BUILTIN_MAX_PARAMS) {
    return ERR_INTERNAL;
  }
  BuiltinArg args[BUILTIN_MAX_PARAMS];
  char *ops[BUILTIN_MAX_PARAMS] = {NULL};
  char *dest = NULL;
  int err = ERR_OK;
  for (size_t i = 0; i < argc && err == ERR_OK; i++) {
    ops[i] = operand(c, c->params[i]);
    args[i].op = ops[i];
    args[i].type = operand_type(c->params[i], c->param_types[i]);
    if (ops[i] == NULL) {
      err = ERR_INTERNAL;
    }
  }
  if (err == ERR_OK && in->res.kind != IR_OPD_NONE) {
    dest = operand(c, &in->res);
    err = dest != NULL ? ERR_OK : ERR_INTERNAL;
  }
  if (err == ERR_OK) {
    err = gen_builtin_call((BuiltinId)in->a1.val.i, args, argc, dest);
  }
  for (size_t i = 0; i < BUILTIN_MAX_PARAMS; i++) {
    free(ops[i]);
  }
  free(dest);
  c->param_count = 0;
  return err;
}

// Navrat z funkce: hodnota do LF@%retval, zruseni ramce
static int gen_return(Codegen *c, const IrInstr *in) {
  if (!c->in_func) {
    return ERR_INTERNAL;
  }
  IrOperand retval = ir_var(RETVAL);
  int err = ERR_OK;
  bool same = in->a1.kind == IR_OPD_VAR && strcmp(in->a1.val.s, RETVAL) == 0;
  if (in->a1.kind == IR_OPD_NONE) {
    IrOperand nil = ir_nil();
    err = emit_instr(c, "MOVE", &retval, &nil, NULL);
  } else if (!same) {
    err = emit_instr(c, "MOVE", &retval, &in->a1, NULL);
  }
  if (err == ERR_OK) {
    emit("POPFRAME");
    emit("RETURN");
  }
  return err;
}

// Nazev instrukce IFJcode26 pro tri- a dvouadresne operace
static const char *simple_name(IrOp op) {
  switch (op) {
  case IR_MOVE:
    return "MOVE";
  case IR_ADD:
    return "ADD";
  case IR_SUB:
    return "SUB";
  case IR_MUL:
    return "MUL";
  case IR_DIV:
    return "DIV"; // Deleni nulou -> chyba 57
  case IR_IDIV:
    return "IDIV";
  case IR_CONCAT:
    return "CONCAT";
  case IR_LT:
    return "LT";
  case IR_GT:
    return "GT";
  case IR_EQ:
    return "EQ";
  case IR_NOT:
    return "NOT";
  case IR_INT2FLOAT:
    return "INT2FLOAT";
  case IR_FLOAT2INT:
    return "FLOAT2INT";
  default:
    return NULL;
  }
}

static int gen_instr(Codegen *c, size_t i) {
  const IrInstr *in = &c->prog->code[i];
  const char *name = simple_name(in->op);
  if (name != NULL) {
    bool unary = in->op == IR_MOVE || in->op == IR_NOT ||
                 in->op == IR_INT2FLOAT || in->op == IR_FLOAT2INT;
    return emit_instr(c, name, &in->res, &in->a1, unary ? NULL : &in->a2);
  }

  switch (in->op) {
  case IR_NOP:
  case IR_DEFVAR: // Definovano na zacatku funkce (define_vars)
    return ERR_OK;
  case IR_LABEL:
    return emit_instr(c, "LABEL", &in->a1, NULL, NULL);
  case IR_JUMP:
    return emit_instr(c, "JUMP", &in->a1, NULL, NULL);
  case IR_JUMPIFEQ:
    return emit_instr(c, "JUMPIFEQ", &in->res, &in->a1, &in->a2);
  case IR_JUMPIFNEQ:
    return emit_instr(c, "JUMPIFNEQ", &in->res, &in->a1, &in->a2);
  case IR_PARAM:
    if (c->param_count >= MAX_PARAMS) {
      return ERR_INTERNAL;
    }
    c->params[c->param_count] = &in->a1;
    c->param_types[c->param_count++] =
        in->a2.kind == IR_OPD_INT ? (DataType)in->a2.val.i : TYPE_UNKNOWN;
    return ERR_OK;
  case IR_CALL:
    return gen_call(c, in);
  case IR_CALL_BUILTIN:
    return gen_call_builtin(c, in);
  case IR_RETURN:
    return gen_return(c, in);
  default:
    return ERR_INTERNAL;
  }
}

// Funkce od FUNC_BEGIN po FUNC_END; vraci index za FUNC_END
static int gen_function(Codegen *c, size_t begin, size_t *next) {
  const IrProgram *p = c->prog;
  size_t end = begin + 1;
  while (end < p->len && p->code[end].op != IR_FUNC_END) {
    end++;
  }

  c->in_func = true;
  int err = emit_instr(c, "LABEL", &p->code[begin].a1, NULL, NULL);
  if (err == ERR_OK) {
    emit("PUSHFRAME");
    emit("DEFVAR LF@%s", RETVAL);
    emit("MOVE LF@%s nil@nil", RETVAL);
    err = define_vars(c, begin + 1, end);
  }
  c->last_op = IR_FUNC_BEGIN;
  for (size_t i = begin + 1; i < end && err == ERR_OK; i++) {
    err = gen_instr(c, i);
    if (p->code[i].op != IR_NOP) {
      c->last_op = p->code[i].op;
    }
  }
  // Pojistka: konec funkce bez RETURN (napr. po optimalizaci)
  if (err == ERR_OK && c->last_op != IR_RETURN && c->last_op != IR_JUMP) {
    emit("POPFRAME");
    emit("RETURN");
  }
  c->in_func = false;
  *next = end < p->len ? end + 1 : end;
  return err;
}

int codegen_program(const IrProgram *prog) {
  if (prog == NULL || prog->error != ERR_OK || emit_status() != ERR_OK) {
    return ERR_INTERNAL;
  }
  gen_builtins_init();
  Codegen c = {.prog = prog};

  // Start programu: kod pred prvni funkci, promenne v GF
  size_t first = 0;
  while (first < prog->len && prog->code[first].op != IR_FUNC_BEGIN) {
    first++;
  }
  emit_set_section(EMIT_SEC_GLOBALS);
  int err = define_vars(&c, 0, first);
  emit_set_section(EMIT_SEC_MAIN);
  for (size_t i = 0; i < first && err == ERR_OK; i++) {
    err = gen_instr(&c, i);
  }
  if (err == ERR_OK) {
    emit("EXIT int@0");
  }

  // Funkce az za EXIT
  emit_set_section(EMIT_SEC_FUNCS);
  size_t i = first;
  while (i < prog->len && err == ERR_OK) {
    if (prog->code[i].op != IR_FUNC_BEGIN) {
      err = ERR_INTERNAL; // Instrukce mimo funkci za startem programu
      break;
    }
    err = gen_function(&c, i, &i);
  }
  emit_set_section(EMIT_SEC_MAIN);
  return err != ERR_OK ? err : emit_status();
}
