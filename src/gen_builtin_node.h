/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef GEN_BUILTIN_NODE_H
#define GEN_BUILTIN_NODE_H

#include "datatype.h"
#include "psa.h"
#include <stdbool.h>

// Prevede promennou name na operand IFJcode26 a jeji staticky typ
// (TYPE_UNKNOWN, pokud neni znam). Operand musi platit do navratu z
// gen_builtin_node. Vraci ERR_OK nebo chybu (napr. ERR_SEM_DEF).
typedef int (*VarResolver)(void *ctx, const char *name, const char **op,
                           DataType *type);

// Je uzel volanim vestavene funkce?
bool is_builtin_call(const ExprNode *node);

// Vygeneruje volani vestavene funkce z uzlu EXPR_CALL a vysledek ulozi
// do dest (NULL -> zahodi). Argumenty musi byt termy (literal, zaporny
// literal nebo promenna).
// Vraci ERR_OK, ERR_SYNTAX, ERR_SEM_DEF, ERR_SEM_PARAM nebo ERR_INTERNAL.
int gen_builtin_node(const ExprNode *call, VarResolver resolve, void *ctx,
                     const char *dest);

#endif // GEN_BUILTIN_NODE_H
