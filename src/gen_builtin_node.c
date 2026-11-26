/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "gen_builtin_node.h"
#include "builtins.h"
#include "emit.h"
#include "error.h"
#include "gen_builtins.h"
#include <stdlib.h>

bool is_builtin_call(const ExprNode *node) {
  return node != NULL && node->type == EXPR_CALL &&
         node->value.str_val != NULL &&
         builtin_find(node->value.str_val) != NULL;
}

// PSA uklada zaporny literal -5 jako 0 - 5
static bool is_negative_literal(const ExprNode *node) {
  return node->type == EXPR_SUB && node->left != NULL && node->right != NULL &&
         node->left->type == EXPR_INT && node->left->value.int_val == 0 &&
         (node->right->type == EXPR_INT || node->right->type == EXPR_DOUBLE);
}

// Prevede term na argument; *owned je alokovany operand k uvolneni
static int term_to_arg(const ExprNode *term, VarResolver resolve, void *ctx,
                       BuiltinArg *arg, char **owned) {
  *owned = NULL;
  if (term == NULL) {
    return ERR_INTERNAL;
  }

  if (is_negative_literal(term)) {
    const ExprNode *lit = term->right;
    if (lit->type == EXPR_INT) {
      *owned = op_int(-lit->value.int_val);
      arg->type = TYPE_INT;
    } else {
      *owned = op_float(-lit->value.double_val);
      arg->type = TYPE_DOUBLE;
    }
    if (*owned == NULL) {
      return ERR_INTERNAL;
    }
    arg->op = *owned;
    return ERR_OK;
  }

  switch (term->type) {
  case EXPR_INT:
    *owned = op_int(term->value.int_val);
    arg->type = TYPE_INT;
    break;
  case EXPR_DOUBLE:
    *owned = op_float(term->value.double_val);
    arg->type = TYPE_DOUBLE;
    break;
  case EXPR_STRING:
    if (term->value.str_val == NULL) {
      return ERR_INTERNAL;
    }
    *owned = op_string(term->value.str_val);
    arg->type = TYPE_STRING;
    break;
  case EXPR_UNIT:
    *owned = op_nil();
    arg->type = TYPE_UNIT;
    break;
  case EXPR_ID: {
    if (resolve == NULL || term->value.str_val == NULL) {
      return ERR_INTERNAL;
    }
    const char *op = NULL;
    DataType type = TYPE_UNKNOWN;
    int err = resolve(ctx, term->value.str_val, &op, &type);
    if (err != ERR_OK) {
      return err;
    }
    if (op == NULL) {
      return ERR_INTERNAL;
    }
    arg->op = op;
    arg->type = type;
    return ERR_OK;
  }
  default:
    // Bez rozsireni FUNEXP smi byt argumentem jen term
    return ERR_SYNTAX;
  }

  if (*owned == NULL) {
    return ERR_INTERNAL;
  }
  arg->op = *owned;
  return ERR_OK;
}

int gen_builtin_node(const ExprNode *call, VarResolver resolve, void *ctx,
                     const char *dest) {
  if (call == NULL || call->type != EXPR_CALL ||
      call->value.str_val == NULL) {
    return ERR_INTERNAL;
  }
  const BuiltinInfo *info = builtin_find(call->value.str_val);
  if (info == NULL) {
    return ERR_SEM_DEF;
  }
  if (call->arg_count != info->param_count) {
    return ERR_SEM_PARAM;
  }
  if (call->arg_count > 0 && call->args == NULL) {
    return ERR_INTERNAL;
  }

  BuiltinArg args[BUILTIN_MAX_PARAMS];
  char *owned[BUILTIN_MAX_PARAMS] = {NULL};
  int err = ERR_OK;

  for (size_t i = 0; i < call->arg_count && err == ERR_OK; i++) {
    err = term_to_arg(call->args[i], resolve, ctx, &args[i], &owned[i]);
    // Neznamy typ (TYPE_UNKNOWN) overi semantika, kod rozhodne za behu
    if (err == ERR_OK && args[i].type != TYPE_UNKNOWN &&
        !builtin_param_accepts(info->params[i], args[i].type)) {
      err = ERR_SEM_PARAM;
    }
  }
  if (err == ERR_OK) {
    err = gen_builtin_call(info->id, args, call->arg_count, dest);
  }

  for (size_t i = 0; i < BUILTIN_MAX_PARAMS; i++) {
    free(owned[i]);
  }
  return err;
}
