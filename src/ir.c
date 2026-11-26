/**
 * Autor: Martin Mika (xmikama00)
 *
 * [AI] Pri vytvareni tohoto souboru byla vyuzita AI (Claude - Opus 5.5) - debugging, komentare, ruzna konzultace k reseni problemu.
 */

#include "ir.h"
#include "error.h"
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

#define IR_INITIAL_CAP 64

static char *str_dup(const char *s) {
  size_t n = strlen(s) + 1;
  char *p = (char *)malloc(n);
  if (p != NULL) {
    memcpy(p, s, n);
  }
  return p;
}

static bool opd_has_string(IrOperandKind k) {
  return k == IR_OPD_VAR || k == IR_OPD_STRING || k == IR_OPD_FUNC;
}

void ir_init(IrProgram *prog) {
  prog->code = NULL;
  prog->len = prog->cap = 0;
  prog->temp_count = 0;
  prog->label_count = 0;
  prog->error = ERR_OK;
}

void ir_free(IrProgram *prog) {
  for (size_t i = 0; i < prog->len; i++) {
    ir_opd_free(&prog->code[i].res);
    ir_opd_free(&prog->code[i].a1);
    ir_opd_free(&prog->code[i].a2);
  }
  free(prog->code);
  ir_init(prog);
}

IrOperand ir_none(void) {
  IrOperand o = {.kind = IR_OPD_NONE};
  return o;
}

IrOperand ir_int(int64_t v) {
  IrOperand o = {.kind = IR_OPD_INT, .val.i = v};
  return o;
}

IrOperand ir_double(double v) {
  IrOperand o = {.kind = IR_OPD_DOUBLE, .val.d = v};
  return o;
}

IrOperand ir_bool(bool v) {
  IrOperand o = {.kind = IR_OPD_BOOL, .val.b = v};
  return o;
}

IrOperand ir_nil(void) {
  IrOperand o = {.kind = IR_OPD_NIL};
  return o;
}

// Retezec se zde nekopiruje (const se jen docasne odstrani), kopii udela
// az ir_emit; operand tak lze bezpecne predat primo z tokenu/uzlu stromu
IrOperand ir_string(const char *s) {
  IrOperand o = {.kind = IR_OPD_STRING, .val.s = (char *)s};
  return o;
}

IrOperand ir_var(const char *name) {
  IrOperand o = {.kind = IR_OPD_VAR, .val.s = (char *)name};
  return o;
}

IrOperand ir_func(const char *name) {
  IrOperand o = {.kind = IR_OPD_FUNC, .val.s = (char *)name};
  return o;
}

IrOperand ir_new_temp(IrProgram *prog) {
  IrOperand o = {.kind = IR_OPD_TEMP, .val.i = prog->temp_count++};
  return o;
}

IrOperand ir_new_label(IrProgram *prog) {
  IrOperand o = {.kind = IR_OPD_LABEL, .val.i = prog->label_count++};
  return o;
}

int ir_opd_dup(const IrOperand *src, IrOperand *dst) {
  *dst = *src;
  if (opd_has_string(src->kind) && src->val.s != NULL) {
    dst->val.s = str_dup(src->val.s);
    if (dst->val.s == NULL) {
      dst->kind = IR_OPD_NONE;
      return ERR_INTERNAL;
    }
  }
  return ERR_OK;
}

void ir_opd_free(IrOperand *o) {
  if (opd_has_string(o->kind)) {
    free(o->val.s);
  }
  o->kind = IR_OPD_NONE;
  o->val.s = NULL;
}

int ir_emit(IrProgram *prog, IrOp op, IrOperand res, IrOperand a1,
            IrOperand a2) {
  if (prog->error != ERR_OK) {
    return prog->error;
  }
  if (prog->len == prog->cap) {
    size_t new_cap = prog->cap ? prog->cap * 2 : IR_INITIAL_CAP;
    IrInstr *tmp = (IrInstr *)realloc(prog->code, new_cap * sizeof(IrInstr));
    if (tmp == NULL) {
      prog->error = ERR_INTERNAL;
      return ERR_INTERNAL;
    }
    prog->code = tmp;
    prog->cap = new_cap;
  }
  IrInstr *in = &prog->code[prog->len];
  in->op = op;
  in->line = 0;
  in->res = in->a1 = in->a2 = ir_none();
  if (ir_opd_dup(&res, &in->res) != ERR_OK ||
      ir_opd_dup(&a1, &in->a1) != ERR_OK ||
      ir_opd_dup(&a2, &in->a2) != ERR_OK) {
    ir_opd_free(&in->res);
    ir_opd_free(&in->a1);
    prog->error = ERR_INTERNAL;
    return ERR_INTERNAL;
  }
  prog->len++;
  return ERR_OK;
}

bool ir_is_const(const IrOperand *o) {
  return o->kind == IR_OPD_INT || o->kind == IR_OPD_DOUBLE ||
         o->kind == IR_OPD_STRING || o->kind == IR_OPD_BOOL ||
         o->kind == IR_OPD_NIL;
}

bool ir_opd_equal(const IrOperand *x, const IrOperand *y) {
  if (x->kind != y->kind) {
    return false;
  }
  switch (x->kind) {
  case IR_OPD_NONE:
  case IR_OPD_NIL:
    return true;
  case IR_OPD_INT:
  case IR_OPD_TEMP:
  case IR_OPD_LABEL:
    return x->val.i == y->val.i;
  case IR_OPD_DOUBLE:
    return x->val.d == y->val.d;
  case IR_OPD_BOOL:
    return x->val.b == y->val.b;
  case IR_OPD_VAR:
  case IR_OPD_STRING:
  case IR_OPD_FUNC:
    return strcmp(x->val.s, y->val.s) == 0;
  }
  return false;
}

static const char *op_names[IR_OP_COUNT] = {
    [IR_NOP] = "NOP",
    [IR_DEFVAR] = "DEFVAR",
    [IR_MOVE] = "MOVE",
    [IR_ADD] = "ADD",
    [IR_SUB] = "SUB",
    [IR_MUL] = "MUL",
    [IR_DIV] = "DIV",
    [IR_IDIV] = "IDIV",
    [IR_CONCAT] = "CONCAT",
    [IR_LT] = "LT",
    [IR_GT] = "GT",
    [IR_EQ] = "EQ",
    [IR_NOT] = "NOT",
    [IR_INT2FLOAT] = "INT2FLOAT",
    [IR_FLOAT2INT] = "FLOAT2INT",
    [IR_LABEL] = "LABEL",
    [IR_JUMP] = "JUMP",
    [IR_JUMPIFEQ] = "JUMPIFEQ",
    [IR_JUMPIFNEQ] = "JUMPIFNEQ",
    [IR_FUNC_BEGIN] = "FUNC_BEGIN",
    [IR_FUNC_END] = "FUNC_END",
    [IR_PARAM] = "PARAM",
    [IR_CALL] = "CALL",
    [IR_CALL_BUILTIN] = "CALL_BUILTIN",
    [IR_RETURN] = "RETURN",
};

const char *ir_op_name(IrOp op) {
  return (op >= 0 && op < IR_OP_COUNT) ? op_names[op] : "?";
}

static void dump_opd(const IrOperand *o, FILE *out) {
  switch (o->kind) {
  case IR_OPD_NONE:
    fputs("_", out);
    break;
  case IR_OPD_VAR:
    fputs(o->val.s, out);
    break;
  case IR_OPD_TEMP:
    fprintf(out, "%%t%" PRId64, o->val.i);
    break;
  case IR_OPD_INT:
    fprintf(out, "%" PRId64, o->val.i);
    break;
  case IR_OPD_DOUBLE:
    fprintf(out, "%g", o->val.d);
    break;
  case IR_OPD_STRING:
    fprintf(out, "\"%s\"", o->val.s);
    break;
  case IR_OPD_BOOL:
    fputs(o->val.b ? "true" : "false", out);
    break;
  case IR_OPD_NIL:
    fputs("nil", out);
    break;
  case IR_OPD_LABEL:
    fprintf(out, "L%" PRId64, o->val.i);
    break;
  case IR_OPD_FUNC:
    fprintf(out, "@%s", o->val.s);
    break;
  }
}

// Format: "OP res, a1, a2"; nepouzite (NONE) operandy se vynechaji
void ir_dump(const IrProgram *prog, FILE *out) {
  for (size_t i = 0; i < prog->len; i++) {
    const IrInstr *in = &prog->code[i];
    if (in->op == IR_NOP) {
      continue;
    }
    fputs(in->op == IR_LABEL || in->op == IR_FUNC_BEGIN ? "" : "  ", out);
    fputs(ir_op_name(in->op), out);
    const IrOperand *ops[3] = {&in->res, &in->a1, &in->a2};
    bool first = true;
    for (int k = 0; k < 3; k++) {
      if (ops[k]->kind == IR_OPD_NONE) {
        continue;
      }
      fputs(first ? " " : ", ", out);
      dump_opd(ops[k], out);
      first = false;
    }
    fputc('\n', out);
  }
}
