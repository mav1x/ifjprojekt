/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "gen_stmt.h"
#include "builtins.h"
#include "emit.h"
#include "error.h"
#include "gen_builtin_node.h"
#include "gen_expr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DISCARD "GF@$$sres" // Cil zahozene hodnoty samostatneho vyrazu
#define UNIT_VALUE "nil@nil"

static bool temps_defined = false;

void gen_stmt_init(void) { temps_defined = false; }

static void ensure_temps(void) {
  if (temps_defined) {
    return;
  }
  EmitSection prev = emit_get_section();
  emit_set_section(EMIT_SEC_GLOBALS);
  emit("DEFVAR %s", DISCARD);
  emit_set_section(prev);
  temps_defined = true;
}

// Lokalni promenna viditelna v aktualnim miste tela
typedef struct {
  char *name;
  char *op; // LF@name$k
  DataType type;
  bool is_mutable;
} LocalVar;

typedef struct {
  const BodyConfig *cfg;
  LocalVar *vars; // Zasobnik rozsahu platnosti, hleda se od konce
  size_t count;
  size_t cap;
  unsigned decl_counter; // Poradi deklarace ve funkci (pro jmeno LF@x$k)
} GenCtx;

// Jmeno lokalni promenne; $k odlisi promenne pri zastineni
static char *local_op(const char *name, unsigned k) {
  size_t len = strlen(name) + 32;
  char *op = (char *)malloc(len);
  if (op != NULL) {
    snprintf(op, len, "LF@%s$%u", name, k);
  }
  return op;
}

static LocalVar *find_local(GenCtx *g, const char *name) {
  for (size_t i = g->count; i > 0; i--) {
    if (strcmp(g->vars[i - 1].name, name) == 0) {
      return &g->vars[i - 1];
    }
  }
  return NULL;
}

static int resolve(void *ctx, const char *name, const char **op,
                   DataType *type) {
  GenCtx *g = (GenCtx *)ctx;
  LocalVar *v = find_local(g, name);
  if (v != NULL) {
    *op = v->op;
    *type = v->type;
    return ERR_OK;
  }
  if (g->cfg->outer != NULL) {
    return g->cfg->outer(g->cfg->outer_ctx, name, op, type);
  }
  return ERR_SEM_DEF;
}

// Prida promennou do aktualniho rozsahu; op prevezme
static int push_local(GenCtx *g, const char *name, char *op, DataType type,
                      bool is_mutable) {
  if (g->count == g->cap) {
    size_t cap = g->cap == 0 ? 16 : g->cap * 2;
    LocalVar *tmp = (LocalVar *)realloc(g->vars, cap * sizeof(LocalVar));
    if (tmp == NULL) {
      free(op);
      return ERR_INTERNAL;
    }
    g->vars = tmp;
    g->cap = cap;
  }
  size_t len = strlen(name) + 1;
  char *copy = (char *)malloc(len);
  if (copy == NULL) {
    free(op);
    return ERR_INTERNAL;
  }
  memcpy(copy, name, len);
  g->vars[g->count++] = (LocalVar){copy, op, type, is_mutable};
  return ERR_OK;
}

// Zrusi promenne vnorenych rozsahu az po pocet count
static void pop_locals(GenCtx *g, size_t count) {
  while (g->count > count) {
    g->count--;
    free(g->vars[g->count].name);
    free(g->vars[g->count].op);
  }
}

// DEFVAR vsech promennych tela predem, aby se neopakoval v cyklu
static int hoist_block(const Block *block, unsigned *counter) {
  for (size_t i = 0; i < block->count; i++) {
    const Stmt *s = block->items[i];
    if (s == NULL) {
      return ERR_INTERNAL;
    }
    if (s->type == STMT_VAR) {
      if (s->name == NULL) {
        return ERR_INTERNAL;
      }
      char *op = local_op(s->name, ++*counter);
      if (op == NULL) {
        return ERR_INTERNAL;
      }
      emit("DEFVAR %s", op);
      free(op);
    }
    if (s->type == STMT_IF || s->type == STMT_WHILE) {
      int err = hoist_block(&s->then_block, counter);
      if (err == ERR_OK) {
        err = hoist_block(&s->else_block, counter);
      }
      if (err != ERR_OK) {
        return err;
      }
    }
  }
  return ERR_OK;
}

// Hodnota vyrazu nebo volani do dest (NULL -> zahodi); want jako u gen_expr_to
static int gen_value(GenCtx *g, const ExprNode *expr, DataType want,
                     const char *dest, DataType *type) {
  if (expr == NULL) {
    return ERR_INTERNAL;
  }
  DataType t = TYPE_UNKNOWN;
  int err;

  if (expr->type == EXPR_CALL && !is_builtin_call(expr)) {
    if (g->cfg->user_call == NULL) {
      return ERR_INTERNAL;
    }
    err = g->cfg->user_call(g->cfg->user_ctx, expr, resolve, g, dest, &t);
    if (err == ERR_OK && want == TYPE_DOUBLE && t == TYPE_INT) {
      if (dest != NULL) {
        emit("INT2FLOAT %s %s", dest, dest);
      }
      t = TYPE_DOUBLE;
    } else if (err == ERR_OK && want != TYPE_UNKNOWN && t != TYPE_UNKNOWN &&
               want != t) {
      err = ERR_SEM_TYPE;
    }
  } else if (dest == NULL && expr->type == EXPR_CALL) {
    err = gen_builtin_node(expr, resolve, g, NULL);
    t = builtin_find(expr->value.str_val)->ret_type;
  } else if (dest == NULL) {
    err = gen_expr_to(expr, TYPE_UNKNOWN, resolve, g, DISCARD, &t);
  } else {
    err = gen_expr_to(expr, want, resolve, g, dest, &t);
  }

  if (type != NULL) {
    *type = t;
  }
  return err;
}

static int gen_block(GenCtx *g, const Block *block, const char *dest,
                     DataType want);

// Prikaz; je-li posledni v bloku, ulozi vysledek bloku do dest
static int gen_stmt(GenCtx *g, const Stmt *s, const char *dest,
                    DataType want) {
  int err = ERR_OK;
  bool unit_result = true; // Vysledkem prikazu je ()

  switch (s->type) {
  case STMT_VAR: {
    char *op = local_op(s->name, ++g->decl_counter);
    if (op == NULL) {
      return ERR_INTERNAL;
    }
    // Inicializace se vyhodnoti pred zastinenim stejnojmenne promenne
    DataType t;
    err = gen_value(g, s->expr, s->decl_type, op, &t);
    if (err != ERR_OK) {
      free(op);
      return err;
    }
    if (s->decl_type != TYPE_UNKNOWN) {
      t = s->decl_type;
    }
    err = push_local(g, s->name, op, t, s->is_mutable);
    break;
  }
  case STMT_ASSIGN: {
    if (s->name == NULL) {
      return ERR_INTERNAL;
    }
    LocalVar *v = find_local(g, s->name);
    if (v == NULL) {
      // Parametr existuje, ale je nemodifikovatelny
      const char *op;
      DataType t;
      return resolve(g, s->name, &op, &t) == ERR_OK ? ERR_SEM_CONST
                                                    : ERR_SEM_DEF;
    }
    if (!v->is_mutable) {
      return ERR_SEM_CONST;
    }
    err = gen_value(g, s->expr, v->type, v->op, NULL);
    break;
  }
  case STMT_EXPR:
    if (dest != NULL && want != TYPE_UNIT) {
      err = gen_value(g, s->expr, want, dest, NULL);
      unit_result = false;
    } else {
      // Funkce typu Unit hodnotu posledniho vyrazu zahodi
      err = gen_value(g, s->expr, TYPE_UNKNOWN, NULL, NULL);
    }
    break;
  case STMT_IF: {
    char *l_else = label_new("if_else");
    char *l_end = label_new("if_end");
    if (l_else == NULL || l_end == NULL) {
      err = ERR_INTERNAL;
    }
    if (err == ERR_OK) {
      err = gen_cond_jump(s->expr, resolve, g, l_else);
    }
    if (err == ERR_OK) {
      err = gen_block(g, &s->then_block, dest, want);
    }
    if (err == ERR_OK) {
      emit("JUMP %s", l_end);
      emit("LABEL %s", l_else);
      err = gen_block(g, &s->else_block, dest, want);
    }
    if (err == ERR_OK) {
      emit("LABEL %s", l_end);
    }
    free(l_else);
    free(l_end);
    unit_result = false; // Vysledek ulozily vetve
    break;
  }
  case STMT_WHILE: {
    char *l_start = label_new("while");
    char *l_end = label_new("while_end");
    if (l_start == NULL || l_end == NULL) {
      err = ERR_INTERNAL;
    }
    if (err == ERR_OK) {
      emit("LABEL %s", l_start);
      err = gen_cond_jump(s->expr, resolve, g, l_end);
    }
    if (err == ERR_OK) {
      err = gen_block(g, &s->then_block, NULL, TYPE_UNKNOWN);
    }
    if (err == ERR_OK) {
      emit("JUMP %s", l_start);
      emit("LABEL %s", l_end);
    }
    free(l_start);
    free(l_end);
    break;
  }
  case STMT_RETURN: {
    const BodyConfig *cfg = g->cfg;
    if (cfg->ret_label == NULL) {
      return ERR_INTERNAL;
    }
    if (s->expr != NULL) {
      err = gen_value(g, s->expr, cfg->ret_type, cfg->ret_dest, NULL);
    } else if (cfg->ret_dest != NULL) {
      emit("MOVE %s %s", cfg->ret_dest, UNIT_VALUE);
    }
    if (err == ERR_OK) {
      emit("JUMP %s", cfg->ret_label);
    }
    unit_result = false; // Za return se nepokracuje
    break;
  }
  default:
    return ERR_INTERNAL;
  }

  if (err == ERR_OK && unit_result && dest != NULL) {
    emit("MOVE %s %s", dest, UNIT_VALUE);
  }
  return err;
}

// Blok s vlastnim rozsahem platnosti
static int gen_block(GenCtx *g, const Block *block, const char *dest,
                     DataType want) {
  size_t scope = g->count;
  int err = ERR_OK;
  for (size_t i = 0; i < block->count && err == ERR_OK; i++) {
    bool last = (i + 1 == block->count);
    err = gen_stmt(g, block->items[i], last ? dest : NULL, want);
  }
  if (err == ERR_OK && block->count == 0 && dest != NULL) {
    emit("MOVE %s %s", dest, UNIT_VALUE);
  }
  pop_locals(g, scope);
  return err;
}

int gen_body(const Block *body, const BodyConfig *cfg) {
  if (body == NULL || cfg == NULL || emit_status() != ERR_OK) {
    return ERR_INTERNAL;
  }
  ensure_temps();
  GenCtx g = {cfg, NULL, 0, 0, 0};
  unsigned count = 0;
  int err = hoist_block(body, &count);
  if (err == ERR_OK) {
    err = gen_block(&g, body, cfg->ret_dest, cfg->ret_type);
  }
  pop_locals(&g, 0);
  free(g.vars);
  return err != ERR_OK ? err : emit_status();
}
