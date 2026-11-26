/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Lucas Neuman (xneumal00)
 * Poznamka: Casti kodu, nazvy promennych, komentare a opravy chyb (bugfixing)
 * byly vytvoreny s asistenci AI (Gemini).
 */

#include "psa.h"
#include "error.h"
#include <stdlib.h>
#include <string.h>

#define PSA_STACK_CAP 256

typedef enum {
  PREC_MUL_DIV = 0, // * /
  PREC_ADD_SUB = 1, // + -
  PREC_REL = 2,     // < <= > >=
  PREC_EQ_NEQ = 3,  // == !=
  PREC_LPAREN = 4,  // (
  PREC_RPAREN = 5,  // )
  PREC_ID = 6,      // operand (i)
  PREC_DOLLAR = 7   // konec vyrazu ($)
} PrecIndex;

typedef enum {
  ACT_SHIFT,  // <
  ACT_REDUCE, // >
  ACT_EQUAL,  // =
  ACT_ERR,    // X
  ACT_OK      // OK
} PrecAction;

// Precedencni tabulka [vrchol zasobniku][vstupni token]
// (Cast vytvorena za pomoci AI)
static const PrecAction prec_table[8][8] =
    {
        //               */         +-         <>         ==!=       ( ) i $
        /* * /      */ {ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE,
                        ACT_SHIFT, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE},
        /* + -      */
        {ACT_SHIFT, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE,
         ACT_SHIFT, ACT_REDUCE},
        /* < <= > >=*/
        {ACT_SHIFT, ACT_SHIFT, ACT_ERR, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE,
         ACT_SHIFT, ACT_REDUCE},
        /* == !=    */
        {ACT_SHIFT, ACT_SHIFT, ACT_SHIFT, ACT_ERR, ACT_SHIFT, ACT_REDUCE,
         ACT_SHIFT, ACT_REDUCE},
        /* (        */
        {ACT_SHIFT, ACT_SHIFT, ACT_SHIFT, ACT_SHIFT, ACT_SHIFT, ACT_EQUAL,
         ACT_SHIFT, ACT_ERR},
        /* )        */
        {ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_ERR, ACT_REDUCE,
         ACT_ERR, ACT_REDUCE},
        /* i        */
        {ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_ERR, ACT_REDUCE,
         ACT_ERR, ACT_REDUCE},
        /* $        */
        {ACT_SHIFT, ACT_SHIFT, ACT_SHIFT, ACT_SHIFT, ACT_SHIFT, ACT_OK,
         ACT_SHIFT, ACT_OK}};

typedef struct {
  bool is_expr;      // true = neterminal E, false = terminal
  bool has_handle;   // Zarazka '<' pred touto polozkou
  PrecIndex prec;    // Index v tabulce (pro terminal)
  TokenType op_type; // Token operatoru
  ExprNode *node;    // Podstrom AST (pro neterminal E)
} PsaStackItem;

typedef struct {
  PsaStackItem items[PSA_STACK_CAP];
  int top;
} PsaStack;

static bool is_builtin_func(const char *name) {
  static const char *const builtins[] = {
      "print", "readLine",  "readInt", "readDouble", "toStr",
      "toInt", "strLength", "subStr",  "ord",        "chr"};
  for (size_t i = 0; i < sizeof(builtins) / sizeof(builtins[0]); i++) {
    if (strcmp(name, builtins[i]) == 0) {
      return true;
    }
  }
  return false;
}

static void psa_clear_token(Token *tok) {
  if (tok == NULL) {
    return;
  }
  if ((tok->type == TOKEN_ID || tok->type == TOKEN_STRING) &&
      tok->value.str_val != NULL) {
    free(tok->value.str_val);
    tok->value.str_val = NULL;
  }
}

static void psa_stack_init(PsaStack *st) {
  st->top = 0;
  st->items[0].is_expr = false;
  st->items[0].has_handle = false;
  st->items[0].prec = PREC_DOLLAR;
  st->items[0].op_type = TOKEN_EOF;
  st->items[0].node = NULL;
}

static int psa_stack_push(PsaStack *st, PsaStackItem item) {
  if (st->top + 1 >= PSA_STACK_CAP) {
    return ERR_INTERNAL;
  }
  st->items[++st->top] = item;
  return ERR_OK;
}

// Vrati index nejvyssiho terminalu na zasobniku
static int psa_top_terminal_idx(const PsaStack *st) {
  for (int i = st->top; i >= 0; i--) {
    if (!st->items[i].is_expr) {
      return i;
    }
  }
  return 0;
}

static ExprNode *expr_node_create(ExprNodeType type, int line) {
  ExprNode *node = (ExprNode *)calloc(1, sizeof(ExprNode));
  if (node == NULL) {
    return NULL;
  }
  node->type = type;
  node->line = line;
  return node;
}

// Rekurzivni uvolneni stromu vyrazu vcetne argumentu volani funkci
// (Cast vytvorena za pomoci AI)
void expr_tree_free(ExprNode *root) {
  if (root == NULL) {
    return;
  }
  expr_tree_free(root->left);
  expr_tree_free(root->right);

  if (root->type == EXPR_STRING || root->type == EXPR_ID ||
      root->type == EXPR_CALL) {
    free(root->value.str_val);
  }
  if (root->type == EXPR_CALL && root->args != NULL) {
    for (size_t i = 0; i < root->arg_count; i++) {
      expr_tree_free(root->args[i]);
    }
    free(root->args);
  }
  free(root);
}

static PrecIndex token_to_prec(TokenType type) {
  switch (type) {
  case TOKEN_MUL:
  case TOKEN_DIV:
    return PREC_MUL_DIV;
  case TOKEN_PLUS:
  case TOKEN_MINUS:
    return PREC_ADD_SUB;
  case TOKEN_LT:
  case TOKEN_LTE:
  case TOKEN_GT:
  case TOKEN_GTE:
    return PREC_REL;
  case TOKEN_EQ:
  case TOKEN_NEQ:
    return PREC_EQ_NEQ;
  case TOKEN_LPAREN:
    return PREC_LPAREN;
  case TOKEN_RPAREN:
    return PREC_RPAREN;
  case TOKEN_INT:
  case TOKEN_DOUBLE:
  case TOKEN_STRING:
  case TOKEN_ID:
    return PREC_ID;
  default:
    return PREC_DOLLAR;
  }
}

// Nacte argumenty volani funkce (arg1, arg2, ...) a posune *curr za ')'
static int parse_call_args(Token *curr, ExprNode ***out_args,
                           size_t *out_count) {
  *out_args = NULL;
  *out_count = 0;

  int err = get_next_token(curr);
  if (err != ERR_OK) {
    return err;
  }

  if (curr->type == TOKEN_RPAREN) {
    return get_next_token(curr);
  }

  size_t capacity = 4;
  ExprNode **args = (ExprNode **)malloc(capacity * sizeof(ExprNode *));
  if (args == NULL) {
    return ERR_INTERNAL;
  }
  size_t count = 0;

  while (true) {
    while (curr->type == TOKEN_EOL) {
      err = get_next_token(curr);
      if (err != ERR_OK) {
        goto cleanup_err;
      }
    }

    ExprNode *arg_node = NULL;
    err = psa_parse_expr(curr, &arg_node);
    if (err != ERR_OK) {
      goto cleanup_err;
    }

    if (count >= capacity) {
      capacity *= 2;
      ExprNode **tmp =
          (ExprNode **)realloc(args, capacity * sizeof(ExprNode *));
      if (tmp == NULL) {
        expr_tree_free(arg_node);
        err = ERR_INTERNAL;
        goto cleanup_err;
      }
      args = tmp;
    }
    args[count++] = arg_node;

    while (curr->type == TOKEN_EOL) {
      err = get_next_token(curr);
      if (err != ERR_OK) {
        goto cleanup_err;
      }
    }

    if (curr->type == TOKEN_COMMA) {
      err = get_next_token(curr);
      if (err != ERR_OK) {
        goto cleanup_err;
      }
      bool had_eol_after_comma = curr->had_eol_before;
      while (curr->type == TOKEN_EOL) {
        had_eol_after_comma = true;
        err = get_next_token(curr);
        if (err != ERR_OK) {
          goto cleanup_err;
        }
      }
      // Koncova carka je povolena pouze tehdy, pokud mezi ni a ')' je EOL
      if (curr->type == TOKEN_RPAREN) {
        if (!had_eol_after_comma) {
          err = ERR_SYNTAX;
          goto cleanup_err;
        }
        err = get_next_token(curr);
        if (err != ERR_OK) {
          goto cleanup_err;
        }
        break;
      }
    } else if (curr->type == TOKEN_RPAREN) {
      err = get_next_token(curr);
      if (err != ERR_OK) {
        goto cleanup_err;
      }
      break;
    } else {
      err = ERR_SYNTAX;
      goto cleanup_err;
    }
  }

  *out_args = args;
  *out_count = count;
  return ERR_OK;

cleanup_err:
  for (size_t i = 0; i < count; i++) {
    expr_tree_free(args[i]);
  }
  free(args);
  return err;
}

// Nacte jeden operand (literal, promenna, volani funkce nebo unarni minus)
static int parse_operand(Token *curr, ExprNode **out_node) {
  int line = curr->line;
  int err = ERR_OK;

  // Unarni minus (reprezentovano jako 0 - operand)
  if (curr->type == TOKEN_MINUS) {
    err = get_next_token(curr);
    if (err != ERR_OK) {
      return err;
    }
    ExprNode *rhs = NULL;
    if (curr->type == TOKEN_LPAREN) {
      err = get_next_token(curr);
      if (err != ERR_OK) {
        return err;
      }
      err = psa_parse_expr(curr, &rhs);
      if (err != ERR_OK) {
        return err;
      }
      if (curr->type != TOKEN_RPAREN) {
        expr_tree_free(rhs);
        return ERR_SYNTAX;
      }
      err = get_next_token(curr);
      if (err != ERR_OK) {
        expr_tree_free(rhs);
        return err;
      }
    } else {
      err = parse_operand(curr, &rhs);
      if (err != ERR_OK) {
        return err;
      }
    }

    ExprNode *zero = expr_node_create(EXPR_INT, line);
    if (zero == NULL) {
      expr_tree_free(rhs);
      return ERR_INTERNAL;
    }
    zero->value.int_val = 0;

    ExprNode *sub = expr_node_create(EXPR_SUB, line);
    if (sub == NULL) {
      expr_tree_free(zero);
      expr_tree_free(rhs);
      return ERR_INTERNAL;
    }
    sub->left = zero;
    sub->right = rhs;
    *out_node = sub;
    return ERR_OK;
  }

  if (curr->type == TOKEN_INT) {
    ExprNode *node = expr_node_create(EXPR_INT, line);
    if (node == NULL) {
      return ERR_INTERNAL;
    }
    node->value.int_val = curr->value.int_val;
    *out_node = node;
    return get_next_token(curr);
  }

  if (curr->type == TOKEN_DOUBLE) {
    ExprNode *node = expr_node_create(EXPR_DOUBLE, line);
    if (node == NULL) {
      return ERR_INTERNAL;
    }
    node->value.double_val = curr->value.double_val;
    *out_node = node;
    return get_next_token(curr);
  }

  if (curr->type == TOKEN_STRING) {
    ExprNode *node = expr_node_create(EXPR_STRING, line);
    if (node == NULL) {
      free(curr->value.str_val);
      curr->value.str_val = NULL;
      return ERR_INTERNAL;
    }
    node->value.str_val = curr->value.str_val;
    curr->value.str_val = NULL;
    *out_node = node;
    return get_next_token(curr);
  }

  if (curr->type == TOKEN_ID) {
    char *first_id = curr->value.str_val;
    curr->value.str_val = NULL;

    err = get_next_token(curr);
    if (err != ERR_OK) {
      free(first_id);
      return err;
    }

    // Volani funkce jmeno(...)
    if (curr->type == TOKEN_LPAREN) {
      ExprNode *call_node = expr_node_create(EXPR_CALL, line);
      if (call_node == NULL) {
        free(first_id);
        return ERR_INTERNAL;
      }
      call_node->value.str_val = first_id;
      call_node->is_builtin = is_builtin_func(first_id);

      err = parse_call_args(curr, &call_node->args, &call_node->arg_count);
      if (err != ERR_OK) {
        expr_tree_free(call_node);
        return err;
      }
      *out_node = call_node;
      return ERR_OK;
    }

    // Promenna
    ExprNode *id_node = expr_node_create(EXPR_ID, line);
    if (id_node == NULL) {
      free(first_id);
      return ERR_INTERNAL;
    }
    id_node->value.str_val = first_id;
    *out_node = id_node;
    return ERR_OK;
  }

  return ERR_SYNTAX;
}

// Hlavni smycka precedencni syntakticke analyzy a redukce rukojeti
// (Cast vytvorena za pomoci AI)
int psa_parse_expr(Token *current_token, ExprNode **out_root) {
  if (current_token == NULL || out_root == NULL) {
    return ERR_INTERNAL;
  }
  *out_root = NULL;

  PsaStack stack;
  psa_stack_init(&stack);

  int err = ERR_OK;
  bool done = false;

  while (!done) {
    int top_term_idx = psa_top_terminal_idx(&stack);
    PrecIndex stack_prec = stack.items[top_term_idx].prec;
    PrecIndex input_prec = token_to_prec(current_token->type);

    bool is_unary_minus =
        (current_token->type == TOKEN_MINUS && top_term_idx == stack.top &&
         stack_prec != PREC_ID && stack_prec != PREC_RPAREN);
    if (is_unary_minus) {
      input_prec = PREC_ID;
    }

    PrecAction action = prec_table[stack_prec][input_prec];

    switch (action) {
    case ACT_OK:
      if (stack.top == 1 && stack.items[1].is_expr) {
        *out_root = stack.items[1].node;
        done = true;
      } else {
        err = ERR_SYNTAX;
        goto cleanup_stack;
      }
      break;

    case ACT_EQUAL: {
      PsaStackItem rparen_item = {
          .is_expr = false,
          .has_handle = false,
          .prec = PREC_RPAREN,
          .op_type = TOKEN_RPAREN,
          .node = NULL,
      };
      err = psa_stack_push(&stack, rparen_item);
      if (err != ERR_OK) {
        goto cleanup_stack;
      }
      err = get_next_token(current_token);
      if (err != ERR_OK) {
        goto cleanup_stack;
      }
      break;
    }

    case ACT_SHIFT: {
      if (top_term_idx < stack.top) {
        stack.items[top_term_idx + 1].has_handle = true;
      }

      if (input_prec == PREC_ID) {
        ExprNode *op_node = NULL;
        err = parse_operand(current_token, &op_node);
        if (err != ERR_OK) {
          goto cleanup_stack;
        }

        PsaStackItem id_item = {
            .is_expr = false,
            .has_handle = (top_term_idx == stack.top),
            .prec = PREC_ID,
            .op_type = TOKEN_ID,
            .node = op_node,
        };
        err = psa_stack_push(&stack, id_item);
        if (err != ERR_OK) {
          expr_tree_free(op_node);
          goto cleanup_stack;
        }
      } else {
        TokenType op = current_token->type;
        err = get_next_token(current_token);
        if (err != ERR_OK) {
          goto cleanup_stack;
        }

        // Literal Unit '()'
        if (op == TOKEN_LPAREN && current_token->type == TOKEN_RPAREN) {
          int line = current_token->line;
          err = get_next_token(current_token);
          if (err != ERR_OK) {
            goto cleanup_stack;
          }
          ExprNode *unit_node = expr_node_create(EXPR_UNIT, line);
          if (unit_node == NULL) {
            err = ERR_INTERNAL;
            goto cleanup_stack;
          }
          PsaStackItem unit_item = {
              .is_expr = false,
              .has_handle = (top_term_idx == stack.top),
              .prec = PREC_ID,
              .op_type = TOKEN_ID,
              .node = unit_node,
          };
          err = psa_stack_push(&stack, unit_item);
          if (err != ERR_OK) {
            expr_tree_free(unit_node);
            goto cleanup_stack;
          }
          break;
        }

        PsaStackItem op_item = {
            .is_expr = false,
            .has_handle = (top_term_idx == stack.top),
            .prec = input_prec,
            .op_type = op,
            .node = NULL,
        };
        err = psa_stack_push(&stack, op_item);
        if (err != ERR_OK) {
          goto cleanup_stack;
        }
      }
      break;
    }

    case ACT_REDUCE: {
      int handle_start = stack.top;
      while (handle_start > 0 && !stack.items[handle_start].has_handle) {
        handle_start--;
      }
      if (handle_start <= 0) {
        err = ERR_SYNTAX;
        goto cleanup_stack;
      }

      int handle_len = stack.top - handle_start + 1;
      ExprNode *reduced_node = NULL;

      if (handle_len == 1) {
        // Pravidlo E -> i
        PsaStackItem *item = &stack.items[handle_start];
        if (!item->is_expr && item->prec == PREC_ID && item->node != NULL) {
          reduced_node = item->node;
          item->node = NULL;
        } else {
          err = ERR_SYNTAX;
          goto cleanup_stack;
        }
      } else if (handle_len == 3) {
        PsaStackItem *first = &stack.items[handle_start];
        PsaStackItem *mid = &stack.items[handle_start + 1];
        PsaStackItem *last = &stack.items[handle_start + 2];

        if (!first->is_expr && first->prec == PREC_LPAREN && mid->is_expr &&
            !last->is_expr && last->prec == PREC_RPAREN) {
          // Pravidlo E -> ( E )
          reduced_node = mid->node;
          mid->node = NULL;
        } else if (first->is_expr && !mid->is_expr && last->is_expr) {
          // Pravidlo E -> E op E
          ExprNodeType bin_type;
          switch (mid->op_type) {
          case TOKEN_PLUS:
            bin_type = EXPR_ADD;
            break;
          case TOKEN_MINUS:
            bin_type = EXPR_SUB;
            break;
          case TOKEN_MUL:
            bin_type = EXPR_MUL;
            break;
          case TOKEN_DIV:
            bin_type = EXPR_DIV;
            break;
          case TOKEN_EQ:
            bin_type = EXPR_EQ;
            break;
          case TOKEN_NEQ:
            bin_type = EXPR_NEQ;
            break;
          case TOKEN_LT:
            bin_type = EXPR_LT;
            break;
          case TOKEN_LTE:
            bin_type = EXPR_LTE;
            break;
          case TOKEN_GT:
            bin_type = EXPR_GT;
            break;
          case TOKEN_GTE:
            bin_type = EXPR_GTE;
            break;
          default:
            err = ERR_SYNTAX;
            goto cleanup_stack;
          }

          reduced_node = expr_node_create(bin_type, first->node->line);
          if (reduced_node == NULL) {
            err = ERR_INTERNAL;
            goto cleanup_stack;
          }
          reduced_node->left = first->node;
          reduced_node->right = last->node;
          first->node = NULL;
          last->node = NULL;
        } else {
          err = ERR_SYNTAX;
          goto cleanup_stack;
        }
      } else {
        err = ERR_SYNTAX;
        goto cleanup_stack;
      }

      stack.top = handle_start - 1;
      PsaStackItem expr_item = {
          .is_expr = true,
          .has_handle = false,
          .prec = PREC_ID,
          .op_type = TOKEN_EOF,
          .node = reduced_node,
      };
      err = psa_stack_push(&stack, expr_item);
      if (err != ERR_OK) {
        expr_tree_free(reduced_node);
        goto cleanup_stack;
      }
      break;
    }

    case ACT_ERR:
    default:
      err = ERR_SYNTAX;
      goto cleanup_stack;
    }
  }

  return ERR_OK;

cleanup_stack:
  for (int i = 0; i <= stack.top; i++) {
    if (stack.items[i].node != NULL) {
      expr_tree_free(stack.items[i].node);
    }
  }
  psa_clear_token(current_token);
  return err;
}