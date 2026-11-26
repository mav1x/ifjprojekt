/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "stmt.h"
#include <stdlib.h>

void block_free(Block *block) {
  if (block == NULL) {
    return;
  }
  for (size_t i = 0; i < block->count; i++) {
    stmt_free(block->items[i]);
  }
  free(block->items);
  block->items = NULL;
  block->count = 0;
}

void stmt_free(Stmt *stmt) {
  if (stmt == NULL) {
    return;
  }
  free(stmt->name);
  expr_tree_free(stmt->expr);
  block_free(&stmt->then_block);
  block_free(&stmt->else_block);
  free(stmt);
}

void func_free(FuncDef *func) {
  if (func == NULL) {
    return;
  }
  free(func->name);
  for (size_t i = 0; i < func->param_count; i++) {
    free(func->param_names[i]);
  }
  free(func->param_names);
  free(func->param_types);
  block_free(&func->body);
  free(func);
}

void program_free(Program *prog) {
  if (prog == NULL) {
    return;
  }
  for (size_t i = 0; i < prog->count; i++) {
    func_free(prog->funcs[i]);
  }
  free(prog->funcs);
  prog->funcs = NULL;
  prog->count = 0;
}
