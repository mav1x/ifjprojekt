/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef GEN_BUILTIN_NODE_H
#define GEN_BUILTIN_NODE_H

#include "gen_term.h"
#include "psa.h"
#include <stdbool.h>

// Je uzel volanim vestavene funkce?
bool is_builtin_call(const ExprNode *node);

// Vygeneruje volani vestavene funkce z uzlu EXPR_CALL a vysledek ulozi
// do dest (NULL -> zahodi). Argumenty musi byt termy (literal, zaporny
// literal nebo promenna).
// Vraci ERR_OK, ERR_SYNTAX, ERR_SEM_DEF, ERR_SEM_PARAM nebo ERR_INTERNAL.
int gen_builtin_node(const ExprNode *call, VarResolver resolve, void *ctx,
                     const char *dest);

#endif // GEN_BUILTIN_NODE_H
