/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef GEN_TERM_H
#define GEN_TERM_H

#include "datatype.h"
#include "psa.h"
#include <stdbool.h>

// Prevede promennou name na operand IFJcode26 a jeji staticky typ
// (TYPE_UNKNOWN, pokud neni znam). Operand musi platit, dokud se nedokonci
// generovani vyrazu. Vraci ERR_OK nebo chybu (napr. ERR_SEM_DEF).
typedef int (*VarResolver)(void *ctx, const char *name, const char **op,
                           DataType *type);

// Operand termu; owned je alokovana cast, kterou uvolni gen_term_free
typedef struct {
  const char *op;
  DataType type;
  char *owned;
} TermOperand;

// Je uzel term (literal, zaporny literal nebo promenna)?
bool is_term(const ExprNode *node);

// Prevede term na operand IFJcode26; pro jiny uzel vraci ERR_SYNTAX
int gen_term(const ExprNode *term, VarResolver resolve, void *ctx,
             TermOperand *out);

void gen_term_free(TermOperand *term);

#endif // GEN_TERM_H
