/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef GEN_EXPR_H
#define GEN_EXPR_H

#include "datatype.h"
#include "gen_term.h"
#include "psa.h"

// Vynuluje stav generatoru; volat po emit_init() pred prvnim vyrazem
void gen_expr_init(void);

// Urci staticky typ vyrazu bez generovani kodu.
// Vraci ERR_OK, ERR_SEM_TYPE, ERR_SEM_DEF nebo ERR_INTERNAL.
int gen_expr_type(const ExprNode *expr, VarResolver resolve, void *ctx,
                  DataType *type);

// Vypocita vyraz na vrchol datoveho zasobniku; type muze byt NULL
int gen_expr_push(const ExprNode *expr, VarResolver resolve, void *ctx,
                  DataType *type);

// Vypocita vyraz a ulozi ho do dest. Je-li want TYPE_DOUBLE a vyraz Int,
// provede se implicitni konverze; TYPE_UNKNOWN = bez kontroly typu.
int gen_expr_to(const ExprNode *expr, DataType want, VarResolver resolve,
                void *ctx, const char *dest, DataType *type);

// Podminka if/while: skoci na false_label, pokud vyraz neplati
int gen_cond_jump(const ExprNode *cond, VarResolver resolve, void *ctx,
                  const char *false_label);

#endif // GEN_EXPR_H
