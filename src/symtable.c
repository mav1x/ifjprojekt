/**
 * @file symtable.c
 * @brief Implementace tabulky symbolů a vestavěných funkcí IFJ26.
 *
 * Projekt: IFJ26
 * Autor: Jakub Čížek (xcizekj00)
 * Poznámka: Nástroj generativní AI (Google Gemini) byl využit pro pomoc při
 *           generování dokumentačních komentářů, návrhu jednotkových testů a
 *           konzultaci okrajových případů.
 */

#include "symtable.h"
#include "bst.h"
#include "error.h"
#include <stdlib.h>
#include <string.h>

struct SymTable {
  BSTNode *root;
};

static void free_symbol_data(void *ptr) {
  if (ptr == NULL) {
    return;
  }
  Symbol *sym = (Symbol *)ptr;
  free(sym->param_types);
  free(sym);
}

SymTable *symtable_create(void) {
  SymTable *t = (SymTable *)malloc(sizeof(SymTable));
  if (t == NULL) {
    return NULL;
  }
  bst_init(&t->root);
  return t;
}

void symtable_free(SymTable *t) {
  if (t == NULL) {
    return;
  }
  bst_dispose(&t->root, free_symbol_data);
  free(t);
}

int symtable_insert(SymTable *t, const char *key, Symbol **out) {
  if (t == NULL || key == NULL) {
    return ERR_INTERNAL;
  }

  Symbol *sym = (Symbol *)calloc(1, sizeof(Symbol));
  if (sym == NULL) {
    return ERR_INTERNAL;
  }
  sym->type = TYPE_UNKNOWN;

  bool already_exists = false;
  if (!bst_insert(&t->root, key, sym, &already_exists)) {
    free(sym);
    return ERR_INTERNAL;
  }

  if (already_exists) {
    free(sym);
    if (out != NULL) {
      *out = NULL;
    }
    return ERR_SEM_REDEF;
  }

  if (out != NULL) {
    *out = sym;
  }
  return ERR_OK;
}

Symbol *symtable_find(const SymTable *t, const char *key) {
  if (t == NULL || key == NULL) {
    return NULL;
  }
  return (Symbol *)bst_search(t->root, key);
}

static int add_builtin(SymTable *t, const char *name, DataType ret_type,
                       bool is_variadic, size_t param_count,
                       const DataType *params) {
  Symbol *sym = NULL;
  int rc = symtable_insert(t, name, &sym);
  if (rc != ERR_OK) {
    return ERR_INTERNAL;
  }

  sym->kind = SYM_FUNC;
  sym->type = ret_type;
  sym->has_explicit_ret = true;
  sym->is_defined = true;
  sym->is_builtin = true;
  sym->is_variadic = is_variadic;
  sym->param_count = param_count;

  if (param_count > 0 && params != NULL) {
    sym->param_types = (DataType *)malloc(param_count * sizeof(DataType));
    if (sym->param_types == NULL) {
      return ERR_INTERNAL;
    }
    memcpy(sym->param_types, params, param_count * sizeof(DataType));
  }

  return ERR_OK;
}

int symtable_init_builtins(SymTable *global_funcs) {
  if (global_funcs == NULL) {
    return ERR_INTERNAL;
  }

  // 1. print(term) -> Unit (1 parametr libovolného typu -> TYPE_UNKNOWN)
DataType p_print[] = {TYPE_UNKNOWN};
if (add_builtin(global_funcs, "print", TYPE_UNIT, false, 1, p_print) !=
    ERR_OK) {
  return ERR_INTERNAL;
}

  // 2. readLine() -> String
  if (add_builtin(global_funcs, "readLine", TYPE_STRING, false, 0, NULL) !=
      ERR_OK) {
    return ERR_INTERNAL;
  }

  // 3. readInt() -> Int
  if (add_builtin(global_funcs, "readInt", TYPE_INT, false, 0, NULL) !=
      ERR_OK) {
    return ERR_INTERNAL;
  }

  // 4. readDouble() -> Double
  if (add_builtin(global_funcs, "readDouble", TYPE_DOUBLE, false, 0, NULL) !=
      ERR_OK) {
    return ERR_INTERNAL;
  }

  // 5. toStr(term) -> String (1 parametr libovolného typu -> TYPE_UNKNOWN)
  DataType p_tostr[] = {TYPE_UNKNOWN};
  if (add_builtin(global_funcs, "toStr", TYPE_STRING, false, 1, p_tostr) !=
      ERR_OK) {
    return ERR_INTERNAL;
  }

  // 6. toInt(term: Double) -> Int
  DataType p_toint[] = {TYPE_DOUBLE};
  if (add_builtin(global_funcs, "toInt", TYPE_INT, false, 1, p_toint) !=
      ERR_OK) {
    return ERR_INTERNAL;
  }

  // 7. strLength(s: String) -> Int
  DataType p_strlen[] = {TYPE_STRING};
  if (add_builtin(global_funcs, "strLength", TYPE_INT, false, 1, p_strlen) !=
      ERR_OK) {
    return ERR_INTERNAL;
  }

  // 8. subStr(s: String, i: Int, n: Int) -> String
  DataType p_substr[] = {TYPE_STRING, TYPE_INT, TYPE_INT};
  if (add_builtin(global_funcs, "subStr", TYPE_STRING, false, 3, p_substr) !=
      ERR_OK) {
    return ERR_INTERNAL;
  }

  // 9. ord(s: String, i: Int) -> Int
  DataType p_ord[] = {TYPE_STRING, TYPE_INT};
  if (add_builtin(global_funcs, "ord", TYPE_INT, false, 2, p_ord) != ERR_OK) {
    return ERR_INTERNAL;
  }

  // 10. chr(i: Int) -> String
  DataType p_chr[] = {TYPE_INT};
  if (add_builtin(global_funcs, "chr", TYPE_STRING, false, 1, p_chr) !=
      ERR_OK) {
    return ERR_INTERNAL;
  }

  return ERR_OK;
}
