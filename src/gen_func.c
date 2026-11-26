/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "gen_func.h"
#include "builtins.h"
#include "emit.h"
#include "error.h"
#include "gen_builtins.h"
#include "gen_expr.h"
#include "gen_stmt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RETVAL "%retval"
#define FUNC_PREFIX "$$f_"   // Navesti funkce
#define END_PREFIX "$$fend_" // Navesti konce funkce (cil return)

static const FuncDef *find_func(const Program *prog, const char *name) {
  for (size_t i = 0; i < prog->count; i++) {
    if (strcmp(prog->funcs[i]->name, name) == 0) {
      return prog->funcs[i];
    }
  }
  return NULL;
}

static char *make_label(const char *prefix, const char *name) {
  size_t len = strlen(prefix) + strlen(name) + 1;
  char *label = (char *)malloc(len);
  if (label != NULL) {
    snprintf(label, len, "%s%s", prefix, name);
  }
  return label;
}

// Operand i-teho parametru (od 0) v ramci frame
static char *param_op(const char *frame, size_t i) {
  char *op = (char *)malloc(strlen(frame) + 32);
  if (op != NULL) {
    sprintf(op, "%s@%%%zu", frame, i + 1);
  }
  return op;
}

// Parametry volane funkce: LF@%1..n
typedef struct {
  const FuncDef *func;
  char **ops;
} ParamCtx;

static int resolve_param(void *ctx, const char *name, const char **op,
                         DataType *type) {
  const ParamCtx *p = (const ParamCtx *)ctx;
  for (size_t i = 0; i < p->func->param_count; i++) {
    if (strcmp(p->func->param_names[i], name) == 0) {
      *op = p->ops[i];
      *type = p->func->param_types[i];
      return ERR_OK;
    }
  }
  return ERR_SEM_DEF;
}

// Volani uzivatelske funkce (callback pro gen_stmt)
static int gen_user_call(void *ctx, const ExprNode *call, VarResolver resolve,
                         void *rctx, const char *dest, DataType *ret_type) {
  const Program *prog = (const Program *)ctx;
  const FuncDef *f = find_func(prog, call->value.str_val);
  if (f == NULL) {
    return ERR_SEM_DEF;
  }
  if (call->arg_count != f->param_count) {
    return ERR_SEM_PARAM;
  }
  for (size_t i = 0; i < call->arg_count; i++) {
    DataType t;
    int err = gen_expr_type(call->args[i], resolve, rctx, &t);
    if (err != ERR_OK) {
      return err;
    }
    if (!builtin_param_accepts(f->param_types[i], t)) {
      return ERR_SEM_PARAM;
    }
  }

  char *label = make_label(FUNC_PREFIX, f->name);
  if (label == NULL) {
    return ERR_INTERNAL;
  }
  int err = ERR_OK;
  emit("CREATEFRAME");
  // Argumenty zleva doprava, s konverzi Int -> Double podle parametru
  for (size_t i = 0; i < call->arg_count && err == ERR_OK; i++) {
    char *op = param_op("TF", i);
    if (op == NULL) {
      err = ERR_INTERNAL;
      break;
    }
    emit("DEFVAR %s", op);
    err = gen_expr_to(call->args[i], f->param_types[i], resolve, rctx, op,
                      NULL);
    free(op);
  }
  if (err == ERR_OK) {
    emit("CALL %s", label);
    if (dest != NULL) {
      emit("MOVE %s TF@%s", dest, RETVAL);
    }
    *ret_type = f->ret_type;
  }
  free(label);
  return err;
}

static int gen_function(const Program *prog, const FuncDef *f) {
  if (f->ret_type == TYPE_UNKNOWN || (f->param_count > 0 &&
                                      (f->param_names == NULL ||
                                       f->param_types == NULL))) {
    return ERR_INTERNAL;
  }
  char *label = make_label(FUNC_PREFIX, f->name);
  char *end = make_label(END_PREFIX, f->name);
  char **ops = (char **)calloc(f->param_count + 1, sizeof(char *));
  int err = (label != NULL && end != NULL && ops != NULL) ? ERR_OK
                                                           : ERR_INTERNAL;
  for (size_t i = 0; i < f->param_count && err == ERR_OK; i++) {
    ops[i] = param_op("LF", i);
    if (ops[i] == NULL) {
      err = ERR_INTERNAL;
    }
  }

  if (err == ERR_OK) {
    EmitSection prev = emit_get_section();
    emit_set_section(EMIT_SEC_FUNCS);
    emit("LABEL %s", label);
    emit("PUSHFRAME");
    emit("DEFVAR LF@%s", RETVAL);

    ParamCtx params = {f, ops};
    BodyConfig cfg = {resolve_param, &params, gen_user_call, (void *)prog,
                      "LF@" RETVAL,  f->ret_type, end};
    err = gen_body(&f->body, &cfg);

    emit("LABEL %s", end);
    emit("POPFRAME");
    emit("RETURN");
    emit_set_section(prev);
  }

  if (ops != NULL) {
    for (size_t i = 0; i < f->param_count; i++) {
      free(ops[i]);
    }
  }
  free(ops);
  free(label);
  free(end);
  return err;
}

int gen_program(const Program *prog) {
  if (prog == NULL || (prog->count > 0 && prog->funcs == NULL) ||
      emit_status() != ERR_OK) {
    return ERR_INTERNAL;
  }

  const FuncDef *main_func = NULL;
  for (size_t i = 0; i < prog->count; i++) {
    const FuncDef *f = prog->funcs[i];
    if (f == NULL || f->name == NULL) {
      return ERR_INTERNAL;
    }
    if (find_func(prog, f->name) != f) {
      return ERR_SEM_REDEF;
    }
    if (f->is_main) {
      if (main_func != NULL) {
        return ERR_SEM_REDEF;
      }
      main_func = f;
    }
  }
  if (main_func == NULL) {
    return ERR_SEM_DEF;
  }

  gen_builtins_init();
  gen_expr_init();
  gen_stmt_init();

  char *main_label = make_label(FUNC_PREFIX, main_func->name);
  if (main_label == NULL) {
    return ERR_INTERNAL;
  }
  // Start programu; za EXIT nasleduji funkce
  emit_set_section(EMIT_SEC_MAIN);
  emit("CREATEFRAME");
  emit("CALL %s", main_label);
  emit("EXIT int@0");
  free(main_label);

  int err = ERR_OK;
  for (size_t i = 0; i < prog->count && err == ERR_OK; i++) {
    err = gen_function(prog, prog->funcs[i]);
  }
  return err != ERR_OK ? err : emit_status();
}
