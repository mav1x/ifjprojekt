/**
 * Autor: Martin Mika (xmikama00)
 *
 * [AI] Pri vytvareni tohoto souboru byla vyuzita AI (Claude - Opus 5.5) - debugging, komentare, ruzna konzultace k reseni problemu.
 */

#ifndef IR_GEN_H
#define IR_GEN_H

#include "datatype.h"
#include "ir.h"
#include "psa.h"

// Vrati typ listu EXPR_ID (typ promenne) nebo EXPR_CALL uzivatelske funkce
// (navratovy typ). Dodava semanticka analyza z tabulky symbolu
// (Symbol.type ze symtable.h). TYPE_UNKNOWN se toleruje, ale nejlepsi je
// generovat mezikod az po semanticke kontrole cele funkce, kdy jsou typy
// vsech volanych funkci zname.
typedef DataType (*IrTypeLookup)(const ExprNode *leaf, void *ctx);

// Kontext generatoru; jmena promennych v ExprNode uz musi byt unikatni
// (pripadne prejmenovani pri zastineni ma na starost semantika)
typedef struct {
  IrProgram *prog;
  IrTypeLookup type_of;
  void *ctx; // Libovolna data pro callback (napr. ukazatel na symtable)
} IrGen;

// Prelozi vyraz; *out je operand s vysledkem (konstanta, promenna nebo
// docasna promenna), *out_type jeho typ. Operand muze ukazovat do stromu,
// pouzijte ho tedy pred uvolnenim stromu (ir_emit si ho zkopiruje).
// Vraci ERR_OK, ERR_SEM_TYPE (nekompatibilni typy) nebo ERR_INTERNAL.
int ir_gen_expr(IrGen *g, const ExprNode *e, IrOperand *out,
                DataType *out_type);

// Prelozi podminku if/while: skoci na false_label, pokud NEplati.
int ir_gen_cond(IrGen *g, const ExprNode *e, IrOperand false_label);

#endif // IR_GEN_H
