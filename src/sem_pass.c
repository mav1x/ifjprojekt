/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "sem_pass.h"
#include "builtins.h"
#include "error.h"
#include "semantic.h"
#include <stdlib.h>
#include <string.h>

#define MAIN_NAME "@main" // Pod timto jmenem semantika pozna vstupni funkci

// Vysledek bloku podle pravidel navratove hodnoty
typedef enum {
  RES_VALUE,  // Hodnota posledniho prikazu (type)
  RES_RETURN, // Vsechny cesty konci prikazem return
  RES_IF      // Konci prikazem if, ktery neni vyrazem (all_unit)
} ResKind;

typedef struct {
  ResKind kind;
  DataType type;
  bool all_unit; // RES_IF: vysledky vsech vetvi jsou Unit
} BlockRes;

typedef struct {
  SemanticContext *ctx;
  const FuncDef *func;
} SemPass;

static bool is_relational(const ExprNode *e) {
  return e != NULL && (e->type == EXPR_LT || e->type == EXPR_LTE ||
                       e->type == EXPR_GT || e->type == EXPR_GTE ||
                       e->type == EXPR_EQ || e->type == EXPR_NEQ);
}

// Vyraz s pravdivostni hodnotou mimo podminku (i jako argument volani)
static bool has_bool_value(const ExprNode *e) {
  if (is_relational(e)) {
    return true;
  }
  if (e != NULL && e->type == EXPR_CALL) {
    for (size_t i = 0; i < e->arg_count; i++) {
      if (has_bool_value(e->args[i])) {
        return true;
      }
    }
  }
  return false;
}

static const char *sem_name(const FuncDef *f) {
  return f->is_main ? MAIN_NAME : f->name;
}

static int walk_block(SemPass *s, const Block *b, BlockRes *res);

// Vnoreny blok s vlastnim rozsahem platnosti
static int walk_scoped(SemPass *s, const Block *b, BlockRes *res) {
  int err = sem_enter_scope(s->ctx);
  if (err == ERR_OK) {
    err = walk_block(s, b, res);
    sem_leave_scope(s->ctx);
  }
  return err;
}

static int walk_stmt(SemPass *s, const Stmt *st, BlockRes *res) {
  *res = (BlockRes){RES_VALUE, TYPE_UNIT, false};
  // Pravdivostni hodnotu lze bez rozsireni BOOLTHEN pouzit jen v podmince
  if (st->type != STMT_IF && st->type != STMT_WHILE &&
      has_bool_value(st->expr)) {
    return ERR_SEM_TYPE;
  }

  switch (st->type) {
  case STMT_VAR:
    return sem_var_decl(s->ctx, st->name, st->is_mutable, st->decl_type,
                        st->expr, NULL);
  case STMT_ASSIGN:
    return sem_assign(s->ctx, st->name, st->expr, NULL);
  case STMT_EXPR:
    return sem_check_expr(s->ctx, st->expr, &res->type);
  case STMT_RETURN:
    res->kind = RES_RETURN;
    return sem_check_return(s->ctx, st->expr);
  case STMT_WHILE: {
    int err = sem_check_condition(s->ctx, st->expr);
    if (err != ERR_OK) {
      return err;
    }
    BlockRes body;
    return walk_scoped(s, &st->then_block, &body);
  }
  case STMT_IF: {
    int err = sem_check_condition(s->ctx, st->expr);
    BlockRes t, e;
    if (err == ERR_OK) {
      err = walk_scoped(s, &st->then_block, &t);
    }
    if (err == ERR_OK) {
      err = walk_scoped(s, &st->else_block, &e);
    }
    if (err != ERR_OK) {
      return err;
    }
    if (t.kind == RES_RETURN && e.kind == RES_RETURN) {
      res->kind = RES_RETURN;
    } else {
      bool tu = (t.kind == RES_VALUE && t.type == TYPE_UNIT) ||
                (t.kind == RES_IF && t.all_unit);
      bool eu = (e.kind == RES_VALUE && e.type == TYPE_UNIT) ||
                (e.kind == RES_IF && e.all_unit);
      *res = (BlockRes){RES_IF, TYPE_UNIT, tu && eu};
    }
    return ERR_OK;
  }
  default:
    return ERR_INTERNAL;
  }
}

// Vysledkem bloku je vysledek jeho posledniho prikazu
static int walk_block(SemPass *s, const Block *b, BlockRes *res) {
  *res = (BlockRes){RES_VALUE, TYPE_UNIT, false};
  for (size_t i = 0; i < b->count; i++) {
    if (b->items[i] == NULL) {
      return ERR_INTERNAL;
    }
    int err = walk_stmt(s, b->items[i], res);
    if (err != ERR_OK) {
      return err;
    }
  }
  return ERR_OK;
}

// Typ, ktery se preda sem_func_end (pravidla 2-4 navratove hodnoty)
static int result_type(const FuncDef *f, const BlockRes *r, DataType *type) {
  DataType declared = f->ret_type;
  if (declared == TYPE_UNIT) {
    *type = TYPE_UNIT; // Hodnota se vyhodnoti a zahodi
    return ERR_OK;
  }
  switch (r->kind) {
  case RES_RETURN:
    *type = declared; // return vyzaduje uvedeny typ (overi sem_check_return)
    return ERR_OK;
  case RES_IF:
    // if neni vyrazem: jen kdyz typ neni uveden a vsechny vetve jsou Unit
    if (declared == TYPE_UNKNOWN && r->all_unit) {
      *type = TYPE_UNIT;
      return ERR_OK;
    }
    return ERR_SEM_TYPE;
  default:
    *type = r->type;
    return ERR_OK;
  }
}

static int walk_function(SemPass *s, FuncDef *f) {
  s->func = f;
  int err = sem_func_begin(s->ctx, sem_name(f),
                           (const char **)f->param_names, f->param_types,
                           f->param_count, f->ret_type);
  BlockRes r;
  if (err == ERR_OK) {
    err = walk_block(s, &f->body, &r);
  }
  DataType last = TYPE_UNIT;
  if (err == ERR_OK) {
    err = result_type(f, &r, &last);
  }
  if (err == ERR_OK) {
    err = sem_func_end(s->ctx, last);
  }
  // Odvozeny navratovy typ pro generator mezikodu
  if (err == ERR_OK && (f->ret_type == TYPE_UNKNOWN || f->is_main)) {
    f->ret_type = (f->is_main || last == TYPE_UNKNOWN) ? TYPE_UNIT : last;
  }
  return err;
}

/* ---------------- Poradi zpracovani funkci ---------------- */

// Funkce bez uvedeneho typu musi byt zpracovana pred funkcemi, ktere ji
// volaji (jinak neni znam typ jejiho vysledku). Cyklus mezi nimi je
// rekurze bez uvedeneho typu = chyba 6.

static int find_index(const Program *p, const char *name) {
  for (size_t i = 0; i < p->count; i++) {
    if (!p->funcs[i]->is_main && strcmp(p->funcs[i]->name, name) == 0) {
      return (int)i;
    }
  }
  return -1;
}

typedef struct {
  const Program *prog;
  int *state; // 0 = nenavstivena, 1 = rozpracovana, 2 = hotova
  size_t *order;
  size_t order_len;
} Order;

static int visit(Order *o, size_t i);

static int visit_expr(Order *o, size_t self, const ExprNode *e) {
  if (e == NULL) {
    return ERR_OK;
  }
  if (e->type == EXPR_CALL && e->value.str_val != NULL &&
      builtin_find(e->value.str_val) == NULL) {
    int j = find_index(o->prog, e->value.str_val);
    if (j < 0) {
      // Vsechny funkce programu jsou zname predem; jinak by semantika
      // nahlasila az chybu typu vysledku (6) misto nedefinovane funkce (3)
      return ERR_SEM_DEF;
    }
    if ((size_t)j != self &&
        o->prog->funcs[j]->ret_type == TYPE_UNKNOWN) {
      if (o->state[j] == 1) {
        return ERR_SEM_TYPE;
      }
      int err = visit(o, (size_t)j);
      if (err != ERR_OK) {
        return err;
      }
    }
  }
  int err = visit_expr(o, self, e->left);
  if (err == ERR_OK) {
    err = visit_expr(o, self, e->right);
  }
  for (size_t i = 0; i < e->arg_count && err == ERR_OK; i++) {
    err = visit_expr(o, self, e->args[i]);
  }
  return err;
}

static int visit_block(Order *o, size_t self, const Block *b) {
  int err = ERR_OK;
  for (size_t i = 0; i < b->count && err == ERR_OK; i++) {
    const Stmt *st = b->items[i];
    err = visit_expr(o, self, st->expr);
    if (err == ERR_OK) {
      err = visit_block(o, self, &st->then_block);
    }
    if (err == ERR_OK) {
      err = visit_block(o, self, &st->else_block);
    }
  }
  return err;
}

static int visit(Order *o, size_t i) {
  if (o->state[i] == 2) {
    return ERR_OK;
  }
  o->state[i] = 1;
  int err = visit_block(o, i, &o->prog->funcs[i]->body);
  o->state[i] = 2;
  if (err == ERR_OK) {
    o->order[o->order_len++] = i;
  }
  return err;
}

int sem_analyze(Program *prog) {
  if (prog == NULL || (prog->count > 0 && prog->funcs == NULL)) {
    return ERR_INTERNAL;
  }
  for (size_t i = 0; i < prog->count; i++) {
    if (prog->funcs[i] == NULL || prog->funcs[i]->name == NULL) {
      return ERR_INTERNAL;
    }
  }

  SemanticContext *ctx = sem_create();
  int *state = (int *)calloc(prog->count + 1, sizeof(int));
  size_t *order = (size_t *)calloc(prog->count + 1, sizeof(size_t));
  int err = (ctx != NULL && state != NULL && order != NULL) ? ERR_OK
                                                             : ERR_INTERNAL;

  // Signatury predem kvuli doprednym volanim a vzajemne rekurzi
  for (size_t i = 0; i < prog->count && err == ERR_OK; i++) {
    const FuncDef *f = prog->funcs[i];
    if (!f->is_main) {
      err = sem_func_declare(ctx, f->name, f->param_types, f->param_count,
                             f->ret_type);
    }
  }

  Order o = {prog, state, order, 0};
  for (size_t i = 0; i < prog->count && err == ERR_OK; i++) {
    err = visit(&o, i);
  }

  SemPass s = {ctx, NULL};
  for (size_t k = 0; k < o.order_len && err == ERR_OK; k++) {
    err = walk_function(&s, prog->funcs[order[k]]);
  }
  if (err == ERR_OK) {
    err = sem_finalize(ctx);
  }

  free(state);
  free(order);
  sem_free(ctx);
  return err;
}
