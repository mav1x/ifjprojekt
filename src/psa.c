/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Lucas Neuman (xneumal00)
 */

#include "psa.h"
#include "error.h"
#include <stdlib.h>
#include <string.h>

#define PSA_STACK_CAP 256

// Sloupce a radky precedencni tabulky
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

// Akce v precedencni tabulce
typedef enum {
  ACT_SHIFT,  // <
  ACT_REDUCE, // >
  ACT_EQUAL,  // =
  ACT_ERR,    // X
  ACT_OK      // OK
} PrecAction;

// Precedencni tabulka [vrchol zasobniku][vstupni token]
static const PrecAction prec_table[8][8] = {
    //                  */          +-         <>         ==!=          ( ) i $
    /* * /      */ {ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_SHIFT,
                    ACT_REDUCE, ACT_SHIFT, ACT_REDUCE},
    /* + -      */
    {ACT_SHIFT, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE,
     ACT_SHIFT, ACT_REDUCE},
    /* < <= > >=*/
    {ACT_SHIFT, ACT_SHIFT, ACT_ERR, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE,
     ACT_SHIFT, ACT_REDUCE},
    /* == !=    */
    {ACT_SHIFT, ACT_SHIFT, ACT_SHIFT, ACT_ERR, ACT_SHIFT, ACT_REDUCE, ACT_SHIFT,
     ACT_REDUCE},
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
    {ACT_SHIFT, ACT_SHIFT, ACT_SHIFT, ACT_SHIFT, ACT_SHIFT, ACT_ERR, ACT_SHIFT,
     ACT_OK}};

// Polozka na zasobniku PSA
typedef struct {
  bool is_expr;      // true = neterminal E (nese node), false = terminal
  bool has_handle;   // Zarazka '<' pred touto polozkou
  PrecIndex prec;    // Index v tabulce (pro terminal)
  TokenType op_type; // Konkretni token operatoru (napr. TOKEN_PLUS)
  ExprNode *node;    // Podstrom AST (pro neterminal E)
} PsaStackItem;

typedef struct {
  PsaStackItem items[PSA_STACK_CAP];
  int top;
} PsaStack;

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

// Najde index nejvyssiho terminalu na zasobniku (ignoruje neterminaly E)
static int psa_top_terminal_idx(const PsaStack *st) {
  for (int i = st->top; i >= 0; i--) {
    if (!st->items[i].is_expr) {
      return i;
    }
  }
  return 0;
}

// Alokuje a vynuluje novy uzel AST
static ExprNode *expr_node_create(ExprNodeType type, int line) {
  ExprNode *node = (ExprNode *)calloc(1, sizeof(ExprNode));
  if (node == NULL) {
    return NULL;
  }
  node->type = type;
  node->line = line;
  return node;
}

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

// Prevede typ tokenu z lexeru na index sloupce/radku v precedencni tabulce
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

// Nacte argumenty volani funkce v zavorkach: (arg1, arg2, ...)
// Pri vstupu *curr ukazuje na oteviraci zavorku '('.
// Po navratu *curr ukazuje na prvni token ZA uzaviraci zavorkou ')'.
static int parse_call_args(Token *curr, ExprNode ***out_args,
                           size_t *out_count) {
  *out_args = NULL;
  *out_count = 0;

  // Posun za '('
  int err = get_next_token(curr);
  if (err != ERR_OK) {
    return err;
  }

  // Prazdny seznam argumentu: foo()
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
    // Povolime pripadne zalomeni radku za '(' nebo ','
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

    if (curr->type == TOKEN_COMMA) {
      err = get_next_token(curr);
      if (err != ERR_OK) {
        goto cleanup_err;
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

// Nacte jeden operand ze vstupu (literal, promenna, volani funkce nebo '()')
// a posune *curr na prvni token za timto operandem.
static int parse_operand(Token *curr, ExprNode **out_node) {
  int line = curr->line;
  int err = ERR_OK;

  // 1. Celociselny literal
  if (curr->type == TOKEN_INT) {
    ExprNode *node = expr_node_create(EXPR_INT, line);
    if (node == NULL) {
      return ERR_INTERNAL;
    }
    node->value.int_val = curr->value.int_val;
    *out_node = node;
    return get_next_token(curr);
  }

  // 2. Desetinny literal
  if (curr->type == TOKEN_DOUBLE) {
    ExprNode *node = expr_node_create(EXPR_DOUBLE, line);
    if (node == NULL) {
      return ERR_INTERNAL;
    }
    node->value.double_val = curr->value.double_val;
    *out_node = node;
    return get_next_token(curr);
  }

  // 3. Retezcovy literal (prebirame vlastnictvi ukazatele str_val z tokenu)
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

  // 4. Literal Unit '()'
  if (curr->type == TOKEN_LPAREN) {
    err = get_next_token(curr);
    if (err != ERR_OK) {
      return err;
    }
    if (curr->type != TOKEN_RPAREN) {
      return ERR_SYNTAX;
    }
    ExprNode *node = expr_node_create(EXPR_UNIT, line);
    if (node == NULL) {
      return ERR_INTERNAL;
    }
    *out_node = node;
    return get_next_token(curr);
  }

  // 5. Identifikator: promenna ID, volani ID(...) nebo vestavene ifj26.ID(...)
  if (curr->type == TOKEN_ID) {
    char *first_id = curr->value.str_val;
    curr->value.str_val = NULL;

    err = get_next_token(curr);
    if (err != ERR_OK) {
      free(first_id);
      return err;
    }

    // 5a. Volani vestavene funkce modulu ifj26: ifj26.jmeno(...)
    if (strcmp(first_id, "ifj26") == 0 && curr->type == TOKEN_DOT) {
      free(first_id);
      err = get_next_token(curr);
      if (err != ERR_OK) {
        return err;
      }
      if (curr->type != TOKEN_ID) {
        free_token(curr);
        return ERR_SYNTAX;
      }

      char *fn_name = curr->value.str_val;
      curr->value.str_val = NULL;

      err = get_next_token(curr);
      if (err != ERR_OK || curr->type != TOKEN_LPAREN) {
        free(fn_name);
        free_token(curr);
        return (err != ERR_OK) ? err : ERR_SYNTAX;
      }

      ExprNode *call_node = expr_node_create(EXPR_CALL, line);
      if (call_node == NULL) {
        free(fn_name);
        return ERR_INTERNAL;
      }
      call_node->value.str_val = fn_name;
      call_node->is_builtin = true;

      err = parse_call_args(curr, &call_node->args, &call_node->arg_count);
      if (err != ERR_OK) {
        expr_tree_free(call_node);
        return err;
      }
      *out_node = call_node;
      return ERR_OK;
    }

    // 5b. Volani uzivatelske funkce: jmeno(...)
    if (curr->type == TOKEN_LPAREN) {
      ExprNode *call_node = expr_node_create(EXPR_CALL, line);
      if (call_node == NULL) {
        free(first_id);
        return ERR_INTERNAL;
      }
      call_node->value.str_val = first_id;
      call_node->is_builtin = false;

      err = parse_call_args(curr, &call_node->args, &call_node->arg_count);
      if (err != ERR_OK) {
        expr_tree_free(call_node);
        return err;
      }
      *out_node = call_node;
      return ERR_OK;
    }

    // 5c. Obycejny odkaz na promennou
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