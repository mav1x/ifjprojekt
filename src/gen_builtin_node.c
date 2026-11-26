/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "gen_builtin_node.h"
#include "builtins.h"
#include "emit.h"
#include "error.h"
#include "gen_builtins.h"
#include "gen_term.h"

bool is_builtin_call(const ExprNode *node) {
  return node != NULL && node->type == EXPR_CALL &&
         node->value.str_val != NULL &&
         builtin_find(node->value.str_val) != NULL;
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
  TermOperand terms[BUILTIN_MAX_PARAMS] = {{NULL, TYPE_UNKNOWN, NULL}};
  int err = ERR_OK;

  // Bez rozsireni FUNEXP smi byt argumentem jen term (jinak ERR_SYNTAX)
  for (size_t i = 0; i < call->arg_count && err == ERR_OK; i++) {
    err = gen_term(call->args[i], resolve, ctx, &terms[i]);
    args[i].op = terms[i].op;
    args[i].type = terms[i].type;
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
    gen_term_free(&terms[i]);
  }
  return err;
}
