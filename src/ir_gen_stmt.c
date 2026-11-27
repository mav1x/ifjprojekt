/**
 * Autor: Martin Mika (xmikama00)
 *
 * [AI] Pri vytvareni tohoto souboru byla vyuzita AI (Claude - Opus 5.5) - debugging, komentare, ruzna konzultace k reseni problemu.
 */

#include "builtins.h"
#include "error.h"
#include "ir_gen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RETVAL "%retval"

// Lokalni promenna nebo parametr viditelny v aktualnim miste
typedef struct {
  const char *name; // Jmeno ve zdrojovem kodu (ukazuje do AST)
  char *ir_name;    // Jmeno v mezikodu (x$k nebo %i)
  DataType type;
  bool is_mutable;
} Local;

typedef struct {
  IrGen g;
  const Program *src;
  const FuncDef *func; // Prave prekladana funkce
  Local *vars;         // Zasobnik rozsahu, hleda se od konce
  size_t count;
  size_t cap;
  unsigned decl_counter;
} StmtGen;

static const FuncDef *find_func(const Program *src, const char *name) {
  for (size_t i = 0; i < src->count; i++) {
    if (strcmp(src->funcs[i]->name, name) == 0) {
      return src->funcs[i];
    }
  }
  return NULL;
}

static Local *find_local(StmtGen *s, const char *name) {
  for (size_t i = s->count; i > 0; i--) {
    if (strcmp(s->vars[i - 1].name, name) == 0) {
      return &s->vars[i - 1];
    }
  }
  return NULL;
}

// Resolver pro ir_gen_expr
static int resolve(void *ctx, const ExprNode *leaf, IrSym *out) {
  StmtGen *s = (StmtGen *)ctx;
  if (leaf->type == EXPR_ID) {
    Local *v = find_local(s, leaf->value.str_val);
    if (v == NULL) {
      return ERR_SEM_DEF;
    }
    *out = (IrSym){ir_var(v->ir_name), v->type, NULL, 0};
    return ERR_OK;
  }
  const FuncDef *f = find_func(s->src, leaf->value.str_val);
  if (f == NULL) {
    return ERR_SEM_DEF;
  }
  *out = (IrSym){ir_none(), f->ret_type, f->param_types, f->param_count};
  if (f->param_count > 0 && f->param_types == NULL) {
    out->params = NULL; // Typy parametru nezname, jen bez konverze
  }
  return ERR_OK;
}

// Prida promennou do aktualniho rozsahu; ir_name prevezme
static int push_local(StmtGen *s, const char *name, char *ir_name,
                      DataType type, bool is_mutable) {
  if (ir_name == NULL) {
    return ERR_INTERNAL;
  }
  if (s->count == s->cap) {
    size_t cap = s->cap == 0 ? 16 : s->cap * 2;
    Local *tmp = (Local *)realloc(s->vars, cap * sizeof(Local));
    if (tmp == NULL) {
      free(ir_name);
      return ERR_INTERNAL;
    }
    s->vars = tmp;
    s->cap = cap;
  }
  s->vars[s->count++] = (Local){name, ir_name, type, is_mutable};
  return ERR_OK;
}

static void pop_locals(StmtGen *s, size_t count) {
  while (s->count > count) {
    free(s->vars[--s->count].ir_name);
  }
}

static char *make_name(const char *fmt, const char *name, unsigned k) {
  size_t len = (name ? strlen(name) : 0) + 32;
  char *buf = (char *)malloc(len);
  if (buf != NULL) {
    if (name != NULL) {
      snprintf(buf, len, fmt, name, k);
    } else {
      snprintf(buf, len, fmt, k);
    }
  }
  return buf;
}

// Hodnota vyrazu do dest (NONE = zahodit), s konverzi na want
static int gen_value(StmtGen *s, const ExprNode *e, IrOperand dest,
                     DataType want, DataType *type) {
  IrOperand v;
  DataType t;
  int err = ir_gen_expr(&s->g, e, &v, &t);
  if (err == ERR_OK && dest.kind != IR_OPD_NONE) {
    err = ir_gen_convert(&s->g, &v, &t, want);
    if (err == ERR_OK) {
      ir_emit(s->g.prog, IR_MOVE, dest, v, ir_none());
    }
  }
  if (type != NULL) {
    *type = t;
  }
  return err != ERR_OK ? err : s->g.prog->error;
}

static int gen_block(StmtGen *s, const Block *b, IrOperand dest,
                     DataType want);

// Prikaz; je-li posledni v bloku, ulozi vysledek bloku do dest
static int gen_stmt(StmtGen *s, const Stmt *st, IrOperand dest,
                    DataType want) {
  IrProgram *prog = s->g.prog;
  int err = ERR_OK;
  bool unit_result = true;

  switch (st->type) {
  case STMT_VAR: {
    char *name = make_name("%s$%u", st->name, ++s->decl_counter);
    if (name == NULL) {
      return ERR_INTERNAL;
    }
    // Inicializace se vyhodnoti pred zastinenim stejnojmenne promenne
    ir_emit(prog, IR_DEFVAR, ir_var(name), ir_none(), ir_none());
    DataType t;
    err = gen_value(s, st->expr, ir_var(name), st->decl_type, &t);
    if (err != ERR_OK) {
      free(name);
      return err;
    }
    if (st->decl_type != TYPE_UNKNOWN) {
      t = st->decl_type;
    }
    err = push_local(s, st->name, name, t, st->is_mutable);
    break;
  }
  case STMT_ASSIGN: {
    Local *v = find_local(s, st->name);
    if (v == NULL) {
      return ERR_SEM_DEF;
    }
    if (!v->is_mutable) {
      return ERR_SEM_CONST;
    }
    err = gen_value(s, st->expr, ir_var(v->ir_name), v->type, NULL);
    break;
  }
  case STMT_EXPR:
    if (dest.kind != IR_OPD_NONE && want != TYPE_UNIT) {
      err = gen_value(s, st->expr, dest, want, NULL);
      unit_result = false;
    } else {
      err = gen_value(s, st->expr, ir_none(), TYPE_UNKNOWN, NULL);
    }
    break;
  case STMT_IF: {
    IrOperand l_else = ir_new_label(prog), l_end = ir_new_label(prog);
    err = ir_gen_cond(&s->g, st->expr, l_else);
    if (err == ERR_OK) {
      err = gen_block(s, &st->then_block, dest, want);
    }
    if (err == ERR_OK) {
      ir_emit(prog, IR_JUMP, ir_none(), l_end, ir_none());
      ir_emit(prog, IR_LABEL, ir_none(), l_else, ir_none());
      err = gen_block(s, &st->else_block, dest, want);
    }
    ir_emit(prog, IR_LABEL, ir_none(), l_end, ir_none());
    unit_result = false; // Vysledek ulozily vetve
    break;
  }
  case STMT_WHILE: {
    IrOperand l_start = ir_new_label(prog), l_end = ir_new_label(prog);
    ir_emit(prog, IR_LABEL, ir_none(), l_start, ir_none());
    err = ir_gen_cond(&s->g, st->expr, l_end);
    if (err == ERR_OK) {
      err = gen_block(s, &st->then_block, ir_none(), TYPE_UNKNOWN);
    }
    ir_emit(prog, IR_JUMP, ir_none(), l_start, ir_none());
    ir_emit(prog, IR_LABEL, ir_none(), l_end, ir_none());
    break;
  }
  case STMT_RETURN: {
    IrOperand v = ir_nil();
    DataType t = TYPE_UNIT;
    if (st->expr != NULL) {
      err = ir_gen_expr(&s->g, st->expr, &v, &t);
      if (err == ERR_OK && s->func->ret_type != TYPE_UNIT) {
        err = ir_gen_convert(&s->g, &v, &t, s->func->ret_type);
      } else if (err == ERR_OK) {
        v = ir_nil(); // Funkce typu Unit vraci ()
      }
    }
    if (err == ERR_OK) {
      ir_emit(prog, IR_RETURN, ir_none(), v, ir_none());
    }
    unit_result = false; // Za return se nepokracuje
    break;
  }
  default:
    return ERR_INTERNAL;
  }

  if (err == ERR_OK && unit_result && dest.kind != IR_OPD_NONE) {
    ir_emit(prog, IR_MOVE, dest, ir_nil(), ir_none());
  }
  return err != ERR_OK ? err : prog->error;
}

// Blok s vlastnim rozsahem platnosti
static int gen_block(StmtGen *s, const Block *b, IrOperand dest,
                     DataType want) {
  size_t scope = s->count;
  int err = ERR_OK;
  for (size_t i = 0; i < b->count && err == ERR_OK; i++) {
    bool last = (i + 1 == b->count);
    err = gen_stmt(s, b->items[i], last ? dest : ir_none(), want);
  }
  if (err == ERR_OK && b->count == 0 && dest.kind != IR_OPD_NONE) {
    ir_emit(s->g.prog, IR_MOVE, dest, ir_nil(), ir_none());
  }
  pop_locals(s, scope);
  return err;
}

static int gen_function(StmtGen *s, const FuncDef *f) {
  IrProgram *prog = s->g.prog;
  if (f->param_count > 0 &&
      (f->param_names == NULL || f->param_types == NULL)) {
    return ERR_INTERNAL;
  }
  s->func = f;
  s->decl_counter = 0;
  ir_emit(prog, IR_FUNC_BEGIN, ir_none(), ir_func(f->name),
          ir_int((int64_t)f->param_count));

  int err = ERR_OK;
  for (size_t i = 0; i < f->param_count && err == ERR_OK; i++) {
    // Parametry jsou nemodifikovatelne
    err = push_local(s, f->param_names[i], make_name("%%%u", NULL,
                                                     (unsigned)i + 1),
                     f->param_types[i], false);
  }
  if (err == ERR_OK) {
    err = gen_block(s, &f->body, ir_var(RETVAL), f->ret_type);
  }
  if (err == ERR_OK) {
    ir_emit(prog, IR_RETURN, ir_none(), ir_var(RETVAL), ir_none());
    ir_emit(prog, IR_FUNC_END, ir_none(), ir_none(), ir_none());
  }
  pop_locals(s, 0);
  return err != ERR_OK ? err : prog->error;
}

int ir_gen_program(const Program *src, IrProgram *prog) {
  if (src == NULL || prog == NULL || (src->count > 0 && src->funcs == NULL)) {
    return ERR_INTERNAL;
  }
  const FuncDef *main_func = NULL;
  for (size_t i = 0; i < src->count; i++) {
    const FuncDef *f = src->funcs[i];
    if (f == NULL || f->name == NULL) {
      return ERR_INTERNAL;
    }
    if (find_func(src, f->name) != f || builtin_find(f->name) != NULL) {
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

  StmtGen s = {{prog, resolve, NULL}, src, NULL, NULL, 0, 0, 0};
  s.g.ctx = &s;
  // Kod mimo funkce = start programu: zavolani vstupni funkce
  ir_emit(prog, IR_CALL, ir_none(), ir_func(main_func->name), ir_int(0));
  int err = prog->error;
  for (size_t i = 0; i < src->count && err == ERR_OK; i++) {
    err = gen_function(&s, src->funcs[i]);
  }
  pop_locals(&s, 0);
  free(s.vars);
  return err != ERR_OK ? err : prog->error;
}
