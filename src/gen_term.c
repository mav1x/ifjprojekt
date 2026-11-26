/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "gen_term.h"
#include "emit.h"
#include "error.h"
#include <stdlib.h>

// PSA uklada zaporny literal -5 jako 0 - 5
static bool is_negative_literal(const ExprNode *node) {
  return node->type == EXPR_SUB && node->left != NULL && node->right != NULL &&
         node->left->type == EXPR_INT && node->left->value.int_val == 0 &&
         (node->right->type == EXPR_INT || node->right->type == EXPR_DOUBLE);
}

bool is_term(const ExprNode *node) {
  if (node == NULL) {
    return false;
  }
  switch (node->type) {
  case EXPR_INT:
  case EXPR_DOUBLE:
  case EXPR_STRING:
  case EXPR_UNIT:
  case EXPR_ID:
    return true;
  default:
    return is_negative_literal(node);
  }
}

int gen_term(const ExprNode *term, VarResolver resolve, void *ctx,
             TermOperand *out) {
  out->op = NULL;
  out->type = TYPE_UNKNOWN;
  out->owned = NULL;
  if (term == NULL) {
    return ERR_INTERNAL;
  }

  if (is_negative_literal(term)) {
    const ExprNode *lit = term->right;
    if (lit->type == EXPR_INT) {
      out->owned = op_int(-lit->value.int_val);
      out->type = TYPE_INT;
    } else {
      out->owned = op_float(-lit->value.double_val);
      out->type = TYPE_DOUBLE;
    }
  } else {
    switch (term->type) {
    case EXPR_INT:
      out->owned = op_int(term->value.int_val);
      out->type = TYPE_INT;
      break;
    case EXPR_DOUBLE:
      out->owned = op_float(term->value.double_val);
      out->type = TYPE_DOUBLE;
      break;
    case EXPR_STRING:
      if (term->value.str_val == NULL) {
        return ERR_INTERNAL;
      }
      out->owned = op_string(term->value.str_val);
      out->type = TYPE_STRING;
      break;
    case EXPR_UNIT:
      out->owned = op_nil();
      out->type = TYPE_UNIT;
      break;
    case EXPR_ID: {
      if (resolve == NULL || term->value.str_val == NULL) {
        return ERR_INTERNAL;
      }
      int err = resolve(ctx, term->value.str_val, &out->op, &out->type);
      if (err != ERR_OK) {
        return err;
      }
      return out->op != NULL ? ERR_OK : ERR_INTERNAL;
    }
    default:
      return ERR_SYNTAX;
    }
  }

  if (out->owned == NULL) {
    return ERR_INTERNAL;
  }
  out->op = out->owned;
  return ERR_OK;
}

void gen_term_free(TermOperand *term) {
  free(term->owned);
  term->owned = NULL;
  term->op = NULL;
}
