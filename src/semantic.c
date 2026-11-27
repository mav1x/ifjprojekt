/**
 * @file semantic.c
 * @brief Implementace sémantického analyzátoru pro překladač jazyka IFJ26.
 * Projekt: IFJ26
 * Autor: Jakub Čížek (xcizekj00)
 * Poznámka: Nástroj generativní AI (Google Gemini) byl využit pro pomoc při
 *           generování dokumentačních komentářů, návrhu jednotkových testů a
 *           konzultaci okrajových případů.
 */

#include "semantic.h"
#include "error.h"
#include <stdlib.h>
#include <string.h>

typedef struct ScopeNode {
  SymTable *table;
  int scope_id;
  struct ScopeNode *parent;
} ScopeNode;

typedef struct PendingCall {
  char *func_name;
  DataType *arg_types;
  size_t arg_count;
  DataType
      expected_ret_type; // TYPE_UNKNOWN pokud se návratová hodnota nekontroluje
  struct PendingCall *next;
} PendingCall;

struct SemanticContext {
  SymTable *global_funcs;
  ScopeNode *scope_stack;
  int next_scope_id;

  Symbol *current_func;
  char *current_func_name;
  bool current_func_has_return;
  bool current_func_is_recursive;
  DataType inferred_return_type;

  int main_count;
  PendingCall *pending_calls;
};

static char *dup_str(const char *s) {
  size_t len = strlen(s) + 1;
  char *copy = (char *)malloc(len);
  if (copy != NULL) {
    memcpy(copy, s, len);
  }
  return copy;
}

static bool is_numeric(DataType t) { return t == TYPE_INT || t == TYPE_DOUBLE; }

static bool is_assignable(DataType target, DataType source) {
  if (target == source) {
    return true;
  }
  if (target == TYPE_DOUBLE && source == TYPE_INT) {
    return true; // implicitní konverze Int -> Double
  }
  return false;
}

static Symbol *lookup_var(const SemanticContext *ctx, const char *name) {
  for (ScopeNode *s = ctx->scope_stack; s != NULL; s = s->parent) {
    Symbol *sym = symtable_find(s->table, name);
    if (sym != NULL) {
      return sym;
    }
  }
  return NULL;
}

static int add_pending_call(SemanticContext *ctx, const char *func_name,
                            const DataType *arg_types, size_t arg_count) {
  PendingCall *pc = (PendingCall *)calloc(1, sizeof(PendingCall));
  if (pc == NULL) {
    return ERR_INTERNAL;
  }
  pc->expected_ret_type = TYPE_UNKNOWN;

  pc->func_name = dup_str(func_name);
  if (pc->func_name == NULL) {
    free(pc);
    return ERR_INTERNAL;
  }

  pc->arg_count = arg_count;
  if (arg_count > 0) {
    pc->arg_types = (DataType *)malloc(arg_count * sizeof(DataType));
    if (pc->arg_types == NULL) {
      free(pc->func_name);
      free(pc);
      return ERR_INTERNAL;
    }
    memcpy(pc->arg_types, arg_types, arg_count * sizeof(DataType));
  }

  pc->next = ctx->pending_calls;
  ctx->pending_calls = pc;
  return ERR_OK;
}

static int validate_call_against_func(const Symbol *func,
                                      const DataType *arg_types,
                                      size_t arg_count) {
  if (func->is_variadic) {
    return ERR_OK; // print(...) přijímá 0..N argumentů libovolného typu
  }

  if (func->param_count != arg_count) {
    return ERR_SEM_PARAM;
  }

  for (size_t i = 0; i < arg_count; i++) {
    DataType expected = func->param_types[i];
    DataType actual = arg_types[i];

    if (expected == TYPE_UNKNOWN) {
      continue; // např. toStr(term) přijímá libovolný typ
    }

    if (!is_assignable(expected, actual)) {
      return ERR_SEM_PARAM;
    }
  }

  return ERR_OK;
}

SemanticContext *sem_create(void) {
  SemanticContext *ctx = (SemanticContext *)calloc(1, sizeof(SemanticContext));
  if (ctx == NULL) {
    return NULL;
  }

  ctx->global_funcs = symtable_create();
  if (ctx->global_funcs == NULL) {
    free(ctx);
    return NULL;
  }

  if (symtable_init_builtins(ctx->global_funcs) != ERR_OK) {
    symtable_free(ctx->global_funcs);
    free(ctx);
    return NULL;
  }

  ctx->next_scope_id = 1;
  ctx->inferred_return_type = TYPE_UNKNOWN;
  return ctx;
}

void sem_free(SemanticContext *ctx) {
  if (ctx == NULL) {
    return;
  }

  while (ctx->scope_stack != NULL) {
    sem_leave_scope(ctx);
  }

  PendingCall *pc = ctx->pending_calls;
  while (pc != NULL) {
    PendingCall *next = pc->next;
    free(pc->func_name);
    free(pc->arg_types);
    free(pc);
    pc = next;
  }

  free(ctx->current_func_name);
  symtable_free(ctx->global_funcs);
  free(ctx);
}

int sem_enter_scope(SemanticContext *ctx) {
  if (ctx == NULL) {
    return ERR_INTERNAL;
  }

  ScopeNode *node = (ScopeNode *)malloc(sizeof(ScopeNode));
  if (node == NULL) {
    return ERR_INTERNAL;
  }

  node->table = symtable_create();
  if (node->table == NULL) {
    free(node);
    return ERR_INTERNAL;
  }

  node->scope_id = ctx->next_scope_id++;
  node->parent = ctx->scope_stack;
  ctx->scope_stack = node;
  return ERR_OK;
}

void sem_leave_scope(SemanticContext *ctx) {
  if (ctx == NULL || ctx->scope_stack == NULL) {
    return;
  }

  ScopeNode *top = ctx->scope_stack;
  ctx->scope_stack = top->parent;
  symtable_free(top->table);
  free(top);
}

static int check_func_call(SemanticContext *ctx, const ExprNode *call_expr,
                           DataType *out_type) {
  const char *fname = call_expr->value.str_val;
  if (fname == NULL) {
    return ERR_INTERNAL;
  }

  // Volání @main v kódu není povoleno
  if (strcmp(fname, "@main") == 0) {
    return ERR_SEM_DEF;
  }

  // Rekurzivní volání sebe sama
  if (ctx->current_func_name != NULL &&
      strcmp(fname, ctx->current_func_name) == 0) {
    ctx->current_func_is_recursive = true;
    if (!ctx->current_func->has_explicit_ret) {
      return ERR_SEM_TYPE; // rekurzivní funkce musí mít explicitní návratový
                           // typ
    }
  }

  // Vyhodnocení typů všech argumentů zleva doprava
  DataType *arg_types = NULL;
  if (call_expr->arg_count > 0) {
    arg_types = (DataType *)malloc(call_expr->arg_count * sizeof(DataType));
    if (arg_types == NULL) {
      return ERR_INTERNAL;
    }
    for (size_t i = 0; i < call_expr->arg_count; i++) {
      int rc = sem_check_expr(ctx, call_expr->args[i], &arg_types[i]);
      if (rc != ERR_OK) {
        free(arg_types);
        return rc;
      }
    }
  }

  Symbol *func = symtable_find(ctx->global_funcs, fname);
  if (func != NULL && func->is_defined) {
    int rc = validate_call_against_func(func, arg_types, call_expr->arg_count);
    free(arg_types);
    if (rc != ERR_OK) {
      return rc;
    }
    if (out_type != NULL) {
      *out_type = func->type;
    }
    return ERR_OK;
  }

  // Dopředné volání funkce definované až níže v souboru
  if (func == NULL) {
    int rc = symtable_insert(ctx->global_funcs, fname, &func);
    if (rc != ERR_OK) {
      free(arg_types);
      return rc;
    }
    func->kind = SYM_FUNC;
    func->is_defined = false;
    func->type = TYPE_UNKNOWN;
  }

  int rc = add_pending_call(ctx, fname, arg_types, call_expr->arg_count);
  free(arg_types);
  if (rc != ERR_OK) {
    return rc;
  }

  if (out_type != NULL) {
    *out_type = func->type; // může být TYPE_UNKNOWN, dokud se funkce nedefinuje
  }
  return ERR_OK;
}

int sem_check_expr(SemanticContext *ctx, const ExprNode *expr,
                   DataType *out_type) {
  if (ctx == NULL || expr == NULL) {
    return ERR_INTERNAL;
  }

  DataType res = TYPE_UNKNOWN;

  switch (expr->type) {
  case EXPR_INT:
    res = TYPE_INT;
    break;

  case EXPR_DOUBLE:
    res = TYPE_DOUBLE;
    break;

  case EXPR_STRING:
    res = TYPE_STRING;
    break;

  case EXPR_UNIT:
    res = TYPE_UNIT;
    break;

  case EXPR_ID: {
    Symbol *var = lookup_var(ctx, expr->value.str_val);
    if (var == NULL) {
      return ERR_SEM_DEF;
    }
    res = var->type;
    break;
  }

  case EXPR_CALL:
    return check_func_call(ctx, expr, out_type);

  case EXPR_ADD:
  case EXPR_SUB:
  case EXPR_MUL:
  case EXPR_DIV: {
    DataType lt = TYPE_UNKNOWN;
    DataType rt = TYPE_UNKNOWN;
    int rc = sem_check_expr(ctx, expr->left, &lt);
    if (rc != ERR_OK) {
      return rc;
    }
    rc = sem_check_expr(ctx, expr->right, &rt);
    if (rc != ERR_OK) {
      return rc;
    }

    if (expr->type == EXPR_ADD && lt == TYPE_STRING && rt == TYPE_STRING) {
      res = TYPE_STRING;
    } else if (is_numeric(lt) && is_numeric(rt)) {
      res = (lt == TYPE_DOUBLE || rt == TYPE_DOUBLE) ? TYPE_DOUBLE : TYPE_INT;
    } else {
      return ERR_SEM_TYPE;
    }
    break;
  }

  case EXPR_LT:
  case EXPR_LTE:
  case EXPR_GT:
  case EXPR_GTE: {
    DataType lt = TYPE_UNKNOWN;
    DataType rt = TYPE_UNKNOWN;
    int rc = sem_check_expr(ctx, expr->left, &lt);
    if (rc != ERR_OK) {
      return rc;
    }
    rc = sem_check_expr(ctx, expr->right, &rt);
    if (rc != ERR_OK) {
      return rc;
    }

    if ((is_numeric(lt) && is_numeric(rt)) ||
        (lt == TYPE_STRING && rt == TYPE_STRING)) {
      res = TYPE_BOOL;
    } else {
      return ERR_SEM_TYPE;
    }
    break;
  }

  case EXPR_EQ:
  case EXPR_NEQ: {
    DataType lt = TYPE_UNKNOWN;
    DataType rt = TYPE_UNKNOWN;
    int rc = sem_check_expr(ctx, expr->left, &lt);
    if (rc != ERR_OK) {
      return rc;
    }
    rc = sem_check_expr(ctx, expr->right, &rt);
    if (rc != ERR_OK) {
      return rc;
    }

    if (lt == rt || (is_numeric(lt) && is_numeric(rt))) {
      res = TYPE_BOOL;
    } else {
      return ERR_SEM_TYPE;
    }
    break;
  }

  default:
    return ERR_INTERNAL;
  }

  if (out_type != NULL) {
    *out_type = res;
  }
  return ERR_OK;
}

int sem_var_decl(SemanticContext *ctx, const char *name, bool is_mutable,
                 DataType annotated_type, const ExprNode *init_expr,
                 Symbol **out_sym) {
  if (ctx == NULL || ctx->scope_stack == NULL || name == NULL ||
      init_expr == NULL) {
    return ERR_INTERNAL;
  }

  DataType init_type = TYPE_UNKNOWN;
  int rc = sem_check_expr(ctx, init_expr, &init_type);
  if (rc != ERR_OK) {
    return rc;
  }

  DataType final_type = init_type;
  if (annotated_type != TYPE_UNKNOWN) {
    if (init_type == TYPE_UNKNOWN) {
      // Dopředné volání funkce: zapiš očekávaný návratový typ pro kontrolu v
      // sem_finalize
      if (ctx->pending_calls != NULL) {
        ctx->pending_calls->expected_ret_type = annotated_type;
      }
    } else if (!is_assignable(annotated_type, init_type)) {
      return ERR_SEM_TYPE;
    }
    final_type = annotated_type;
  } else if (init_type == TYPE_UNKNOWN) {
    return ERR_SEM_TYPE; // bez anotace nelze odvodit typ z ještě nedefinované
                         // funkce
  }

  // Kontrola duplicity jen v nejvnitřnějším (aktuálním) bloku -> povoluje
  // shadowing
  Symbol *sym = NULL;
  rc = symtable_insert(ctx->scope_stack->table, name, &sym);
  if (rc != ERR_OK) {
    return rc; // ERR_SEM_REDEF (4) nebo ERR_INTERNAL (99)
  }

  sym->kind = SYM_VAR;
  sym->type = final_type;
  sym->is_mutable = is_mutable;
  sym->is_param = false;
  sym->scope_id = ctx->scope_stack->scope_id;

  if (out_sym != NULL) {
    *out_sym = sym;
  }
  return ERR_OK;
}

int sem_assign(SemanticContext *ctx, const char *name, const ExprNode *rhs_expr,
               Symbol **out_sym) {
  if (ctx == NULL || name == NULL || rhs_expr == NULL) {
    return ERR_INTERNAL;
  }

  Symbol *var = lookup_var(ctx, name);
  if (var == NULL) {
    return ERR_SEM_DEF;
  }

  if (!var->is_mutable || var->is_param) {
    return ERR_SEM_CONST;
  }

  DataType rhs_type = TYPE_UNKNOWN;
  int rc = sem_check_expr(ctx, rhs_expr, &rhs_type);
  if (rc != ERR_OK) {
    return rc;
  }

  if (!is_assignable(var->type, rhs_type)) {
    return ERR_SEM_TYPE;
  }

  if (out_sym != NULL) {
    *out_sym = var;
  }
  return ERR_OK;
}

int sem_check_condition(SemanticContext *ctx, const ExprNode *cond_expr) {
  DataType cond_type = TYPE_UNKNOWN;
  int rc = sem_check_expr(ctx, cond_expr, &cond_type);
  if (rc != ERR_OK) {
    return rc;
  }

  if (cond_type != TYPE_BOOL) {
    return ERR_SEM_TYPE;
  }

  return ERR_OK;
}

int sem_func_declare(SemanticContext *ctx, const char *name,
                     const DataType *param_types, size_t param_count,
                     DataType ret_type) {
  if (ctx == NULL || name == NULL ||
      (param_count > 0 && param_types == NULL)) {
    return ERR_INTERNAL;
  }
  // Vestavenou nebo uz deklarovanou funkci nemenime (redefinici odhali
  // az sem_func_begin)
  if (symtable_find(ctx->global_funcs, name) != NULL) {
    return ERR_OK;
  }
  Symbol *func = NULL;
  int rc = symtable_insert(ctx->global_funcs, name, &func);
  if (rc != ERR_OK) {
    return rc;
  }
  func->kind = SYM_FUNC;
  func->is_defined = false;
  func->has_explicit_ret = (ret_type != TYPE_UNKNOWN);
  func->type = ret_type;
  func->param_count = param_count;
  if (param_count > 0) {
    func->param_types = (DataType *)malloc(param_count * sizeof(DataType));
    if (func->param_types == NULL) {
      return ERR_INTERNAL;
    }
    memcpy(func->param_types, param_types, param_count * sizeof(DataType));
  }
  return ERR_OK;
}

int sem_func_begin(SemanticContext *ctx, const char *name,
                   const char **param_names, const DataType *param_types,
                   size_t param_count, DataType ret_type) {
  if (ctx == NULL || name == NULL) {
    return ERR_INTERNAL;
  }

  bool is_main = (strcmp(name, "@main") == 0);
  if (is_main) {
    ctx->main_count++;
    if (ctx->main_count > 1) {
      return ERR_SEM_REDEF;
    }
    if (param_count != 0) {
      return ERR_SEM_PARAM;
    }
    if (ret_type != TYPE_UNKNOWN && ret_type != TYPE_UNIT) {
      return ERR_SEM_TYPE;
    }
  }

  Symbol *func = symtable_find(ctx->global_funcs, name);
  if (func != NULL) {
    if (func->is_defined) {
      return ERR_SEM_REDEF;
    }
  } else {
    int rc = symtable_insert(ctx->global_funcs, name, &func);
    if (rc != ERR_OK) {
      return rc;
    }
    func->kind = SYM_FUNC;
  }

  func->is_defined = true;
  func->has_explicit_ret = (ret_type != TYPE_UNKNOWN);
  func->type = is_main ? TYPE_UNIT : ret_type;
  func->param_count = param_count;

  free(func->param_types);
  func->param_types = NULL;
  if (param_count > 0) {
    func->param_types = (DataType *)malloc(param_count * sizeof(DataType));
    if (func->param_types == NULL) {
      return ERR_INTERNAL;
    }
    memcpy(func->param_types, param_types, param_count * sizeof(DataType));
  }

  free(ctx->current_func_name);
  ctx->current_func_name = dup_str(name);
  if (ctx->current_func_name == NULL) {
    return ERR_INTERNAL;
  }

  ctx->current_func = func;
  ctx->current_func_has_return = false;
  ctx->current_func_is_recursive = false;
  ctx->inferred_return_type = TYPE_UNKNOWN;

  int rc = sem_enter_scope(ctx);
  if (rc != ERR_OK) {
    return rc;
  }

  // Parametry vložíme jako nemodifikovatelné lokální proměnné do bloku funkce
  for (size_t i = 0; i < param_count; i++) {
    Symbol *param_sym = NULL;
    rc = symtable_insert(ctx->scope_stack->table, param_names[i], &param_sym);
    if (rc != ERR_OK) {
      return rc; // ERR_SEM_REDEF (4) při duplicitním názvu parametru
    }
    param_sym->kind = SYM_VAR;
    param_sym->type = param_types[i];
    param_sym->is_mutable = false;
    param_sym->is_param = true;
    param_sym->scope_id = ctx->scope_stack->scope_id;
  }

  return ERR_OK;
}

int sem_check_return(SemanticContext *ctx, const ExprNode *ret_expr) {
  if (ctx == NULL || ctx->current_func == NULL) {
    return ERR_INTERNAL;
  }

  // Příkaz return vyžaduje explicitní návratový typ v hlavičce funkce
  if (!ctx->current_func->has_explicit_ret) {
    return ERR_SEM_TYPE;
  }

  ctx->current_func_has_return = true;

  if (ret_expr == NULL) {
    // Samostatný 'return' je povolen pouze u funkcí s explicitním typem Unit
    // (porušení pravidel návratové hodnoty je typová chyba 6)
    if (ctx->current_func->type != TYPE_UNIT) {
      return ERR_SEM_TYPE;
    }
    return ERR_OK;
  }

  DataType expr_type = TYPE_UNKNOWN;
  int rc = sem_check_expr(ctx, ret_expr, &expr_type);
  if (rc != ERR_OK) {
    return rc;
  }

  // Ve funkci typu Unit se hodnota 'return expr' vyhodnotí a zahodí
  if (ctx->current_func->type == TYPE_UNIT) {
    return ERR_OK;
  }

  if (!is_assignable(ctx->current_func->type, expr_type)) {
    return ERR_SEM_TYPE;
  }

  return ERR_OK;
}

int sem_func_end(SemanticContext *ctx, DataType last_expr_type) {
  if (ctx == NULL || ctx->current_func == NULL) {
    return ERR_INTERNAL;
  }

  Symbol *func = ctx->current_func;

  if (func->has_explicit_ret) {
    if (func->type != TYPE_UNIT) {
      if (!is_assignable(func->type, last_expr_type)) {
        return ERR_SEM_TYPE;
      }
    }
  } else {
    // Odvození návratového typu funkce z posledního výrazu těla
    if (last_expr_type == TYPE_UNKNOWN) {
      func->type = TYPE_UNIT;
    } else {
      func->type = last_expr_type;
    }
  }

  sem_leave_scope(ctx);
  ctx->current_func = NULL;
  free(ctx->current_func_name);
  ctx->current_func_name = NULL;
  return ERR_OK;
}

int sem_check_call_stmt(SemanticContext *ctx, const ExprNode *call_expr) {
  if (ctx == NULL || call_expr == NULL || call_expr->type != EXPR_CALL) {
    return ERR_INTERNAL;
  }

  DataType ret_type = TYPE_UNKNOWN;
  return check_func_call(ctx, call_expr, &ret_type);
}

int sem_finalize(SemanticContext *ctx) {
  if (ctx == NULL) {
    return ERR_INTERNAL;
  }

  if (ctx->main_count == 0) {
    return ERR_SEM_DEF;
  }

  for (PendingCall *pc = ctx->pending_calls; pc != NULL; pc = pc->next) {
    Symbol *func = symtable_find(ctx->global_funcs, pc->func_name);
    if (func == NULL || !func->is_defined) {
      return ERR_SEM_DEF;
    }

    int rc = validate_call_against_func(func, pc->arg_types, pc->arg_count);
    if (rc != ERR_OK) {
      return rc;
    }

    if (pc->expected_ret_type != TYPE_UNKNOWN &&
        !is_assignable(pc->expected_ret_type, func->type)) {
      return ERR_SEM_TYPE;
    }
  }

  return ERR_OK;
}