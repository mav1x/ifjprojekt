/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Lucas Neuman (xneumal00)
 * Poznamka: Nazvy promennych, komentare a opravy chyb (bugfixing) byly
 * vytvoreny s asistenci AI (Gemini)..
 */

#ifndef PSA_H
#define PSA_H

#include "scanner.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum {
  // Listy stromu (operandy)
  EXPR_INT,
  EXPR_DOUBLE,
  EXPR_STRING,
  EXPR_UNIT,
  EXPR_ID,
  EXPR_CALL,

  // Binarni operatory
  EXPR_ADD, // +
  EXPR_SUB, // -
  EXPR_MUL, // *
  EXPR_DIV, // /
  EXPR_EQ,  // ==
  EXPR_NEQ, // !=
  EXPR_LT,  // <
  EXPR_LTE, // <=
  EXPR_GT,  // >
  EXPR_GTE  // >=
} ExprNodeType;

typedef struct ExprNode {
  ExprNodeType type;
  int line;

  union {
    int64_t int_val;
    double double_val;
    char *str_val; // STRING, ID nebo jmeno volane funkce
  } value;

  // Potomci pro binarni operatory
  struct ExprNode *left;
  struct ExprNode *right;

  // Parametry pro EXPR_CALL
  bool is_builtin;
  struct ExprNode **args;
  size_t arg_count;
} ExprNode;

// Zpracuje vyraz; po navratu *current_token obsahuje prvni token za vyrazem
int psa_parse_expr(Token *current_token, ExprNode **out_root);

// Uvolni pamet celeho stromu vyrazu
void expr_tree_free(ExprNode *root);

#endif // PSA_H