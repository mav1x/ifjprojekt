/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "gen_expr.h"
#include "builtins.h"
#include "emit.h"
#include "error.h"
#include "gen_builtin_node.h"
#include <stdbool.h>

// Pomocne globalni promenne (definuji se jednou v EMIT_SEC_GLOBALS)
#define TMP_LEFT "GF@$$e0"
#define TMP_RIGHT "GF@$$e1"
#define TMP_CALL "GF@$$e2" // Vysledek volani uvnitr vyrazu

static bool temps_defined = false;

void gen_expr_init(void) { temps_defined = false; }

static void ensure_temps(void) {
  if (temps_defined) {
    return;
  }
  EmitSection prev = emit_get_section();
  emit_set_section(EMIT_SEC_GLOBALS);
  emit("DEFVAR %s", TMP_LEFT);
  emit("DEFVAR %s", TMP_RIGHT);
  emit("DEFVAR %s", TMP_CALL);
  emit_set_section(prev);
  temps_defined = true;
}

static bool is_numeric(DataType t) { return t == TYPE_INT || t == TYPE_DOUBLE; }

static bool is_relational(ExprNodeType t) {
  return t == EXPR_LT || t == EXPR_LTE || t == EXPR_GT || t == EXPR_GTE ||
         t == EXPR_EQ || t == EXPR_NEQ;
}

// Spolecny typ dvou ciselnych operandu (Int -> Double)
static DataType numeric_join(DataType l, DataType r) {
  return (l == TYPE_INT && r == TYPE_INT) ? TYPE_INT : TYPE_DOUBLE;
}

// Typ, na ktery se prevedou operandy porovnani
static DataType compare_type(DataType l, DataType r) {
  return (is_numeric(l) && is_numeric(r)) ? numeric_join(l, r) : l;
}

int gen_expr_type(const ExprNode *expr, VarResolver resolve, void *ctx,
                  DataType *type) {
  if (expr == NULL || type == NULL) {
    return ERR_INTERNAL;
  }

  if (is_term(expr)) {
    TermOperand t;
    int err = gen_term(expr, resolve, ctx, &t);
    *type = t.type;
    gen_term_free(&t);
    if (err == ERR_OK && *type == TYPE_UNKNOWN) {
      return ERR_INTERNAL; // Typ promenne musi dodat semantika
    }
    return err;
  }

  if (expr->type == EXPR_CALL) {
    const BuiltinInfo *info =
        expr->value.str_val != NULL ? builtin_find(expr->value.str_val) : NULL;
    if (info == NULL) {
      return ERR_INTERNAL; // Volani uzivatelske funkce resi generator funkci
    }
    *type = info->ret_type;
    return ERR_OK;
  }

  DataType l, r;
  int err = gen_expr_type(expr->left, resolve, ctx, &l);
  if (err == ERR_OK) {
    err = gen_expr_type(expr->right, resolve, ctx, &r);
  }
  if (err != ERR_OK) {
    return err;
  }

  switch (expr->type) {
  case EXPR_ADD:
    if (l == TYPE_STRING && r == TYPE_STRING) {
      *type = TYPE_STRING;
      return ERR_OK;
    }
    // fallthrough
  case EXPR_SUB:
  case EXPR_MUL:
  case EXPR_DIV:
    if (!is_numeric(l) || !is_numeric(r)) {
      return ERR_SEM_TYPE;
    }
    *type = numeric_join(l, r);
    return ERR_OK;
  case EXPR_LT:
  case EXPR_LTE:
  case EXPR_GT:
  case EXPR_GTE:
    if (!(is_numeric(l) && is_numeric(r)) &&
        !(l == TYPE_STRING && r == TYPE_STRING)) {
      return ERR_SEM_TYPE;
    }
    *type = TYPE_BOOL;
    return ERR_OK;
  case EXPR_EQ:
  case EXPR_NEQ:
    if (l != r && !(is_numeric(l) && is_numeric(r))) {
      return ERR_SEM_TYPE;
    }
    *type = TYPE_BOOL;
    return ERR_OK;
  default:
    return ERR_INTERNAL;
  }
}

static int push_node(const ExprNode *expr, VarResolver resolve, void *ctx,
                     DataType type);

// Vlozi vyraz a pripadne ho prevede z Int na Double
static int push_as(const ExprNode *expr, VarResolver resolve, void *ctx,
                   DataType target) {
  DataType type;
  int err = gen_expr_type(expr, resolve, ctx, &type);
  if (err == ERR_OK) {
    err = push_node(expr, resolve, ctx, type);
  }
  if (err == ERR_OK && type == TYPE_INT && target == TYPE_DOUBLE) {
    emit("INT2FLOATS");
  }
  return err;
}

static int push_binary(const ExprNode *expr, VarResolver resolve, void *ctx,
                       DataType type) {
  DataType l, r;
  int err = gen_expr_type(expr->left, resolve, ctx, &l);
  if (err == ERR_OK) {
    err = gen_expr_type(expr->right, resolve, ctx, &r);
  }
  if (err != ERR_OK) {
    return err;
  }

  // Operandy se prevadi na typ vysledku, u porovnani na spolecny typ
  DataType operand = is_relational(expr->type) ? compare_type(l, r) : type;
  err = push_as(expr->left, resolve, ctx, operand);
  if (err == ERR_OK) {
    err = push_as(expr->right, resolve, ctx, operand);
  }
  if (err != ERR_OK) {
    return err;
  }

  switch (expr->type) {
  case EXPR_ADD:
    if (type == TYPE_STRING) {
      // CONCAT nema zasobnikovou verzi
      emit("POPS %s", TMP_RIGHT);
      emit("POPS %s", TMP_LEFT);
      emit("CONCAT %s %s %s", TMP_LEFT, TMP_LEFT, TMP_RIGHT);
      emit("PUSHS %s", TMP_LEFT);
    } else {
      emit("ADDS");
    }
    break;
  case EXPR_SUB:
    emit("SUBS");
    break;
  case EXPR_MUL:
    emit("MULS");
    break;
  case EXPR_DIV:
    emit(type == TYPE_INT ? "IDIVS" : "DIVS"); // Deleni nulou -> chyba 57
    break;
  case EXPR_LT:
    emit("LTS");
    break;
  case EXPR_GT:
    emit("GTS");
    break;
  case EXPR_LTE:
    emit("GTS");
    emit("NOTS");
    break;
  case EXPR_GTE:
    emit("LTS");
    emit("NOTS");
    break;
  case EXPR_EQ:
    emit("EQS");
    break;
  case EXPR_NEQ:
    emit("EQS");
    emit("NOTS");
    break;
  default:
    return ERR_INTERNAL;
  }
  return ERR_OK;
}

static int push_node(const ExprNode *expr, VarResolver resolve, void *ctx,
                     DataType type) {
  if (is_term(expr)) {
    TermOperand t;
    int err = gen_term(expr, resolve, ctx, &t);
    if (err == ERR_OK) {
      emit("PUSHS %s", t.op);
    }
    gen_term_free(&t);
    return err;
  }
  if (expr->type == EXPR_CALL) {
    int err = gen_builtin_node(expr, resolve, ctx, TMP_CALL);
    if (err == ERR_OK) {
      emit("PUSHS %s", TMP_CALL);
    }
    return err;
  }
  return push_binary(expr, resolve, ctx, type);
}

int gen_expr_push(const ExprNode *expr, VarResolver resolve, void *ctx,
                  DataType *type) {
  if (emit_status() != ERR_OK) {
    return ERR_INTERNAL;
  }
  DataType t;
  int err = gen_expr_type(expr, resolve, ctx, &t);
  if (err != ERR_OK) {
    return err;
  }
  ensure_temps();
  err = push_node(expr, resolve, ctx, t);
  if (err == ERR_OK && type != NULL) {
    *type = t;
  }
  return err != ERR_OK ? err : emit_status();
}

int gen_expr_to(const ExprNode *expr, DataType want, VarResolver resolve,
                void *ctx, const char *dest, DataType *type) {
  if (dest == NULL || emit_status() != ERR_OK) {
    return ERR_INTERNAL;
  }
  DataType t;
  int err = gen_expr_type(expr, resolve, ctx, &t);
  if (err != ERR_OK) {
    return err;
  }
  bool convert = (want == TYPE_DOUBLE && t == TYPE_INT);
  if (want != TYPE_UNKNOWN && want != t && !convert) {
    return ERR_SEM_TYPE;
  }

  if (is_term(expr)) {
    // Term se ulozi primo, bez datoveho zasobniku
    TermOperand term;
    err = gen_term(expr, resolve, ctx, &term);
    if (err == ERR_OK) {
      emit("%s %s %s", convert ? "INT2FLOAT" : "MOVE", dest, term.op);
    }
    gen_term_free(&term);
  } else if (expr->type == EXPR_CALL) {
    err = gen_builtin_node(expr, resolve, ctx, dest);
    if (err == ERR_OK && convert) {
      emit("INT2FLOAT %s %s", dest, dest);
    }
  } else {
    ensure_temps();
    err = push_node(expr, resolve, ctx, t);
    if (err == ERR_OK) {
      if (convert) {
        emit("INT2FLOATS");
      }
      emit("POPS %s", dest);
    }
  }

  if (err == ERR_OK && type != NULL) {
    *type = convert ? TYPE_DOUBLE : t;
  }
  return err != ERR_OK ? err : emit_status();
}

int gen_cond_jump(const ExprNode *cond, VarResolver resolve, void *ctx,
                  const char *false_label) {
  if (false_label == NULL) {
    return ERR_INTERNAL;
  }
  DataType t;
  int err = gen_expr_type(cond, resolve, ctx, &t);
  if (err != ERR_OK) {
    return err;
  }
  if (t != TYPE_BOOL) {
    return ERR_SEM_TYPE; // Podminka musi byt relacni vyraz
  }
  err = gen_expr_push(cond, resolve, ctx, NULL);
  if (err == ERR_OK) {
    emit("PUSHS bool@false");
    emit("JUMPIFEQS %s", false_label);
  }
  return err != ERR_OK ? err : emit_status();
}
