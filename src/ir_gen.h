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
#include "stmt.h"
#include <stddef.h>

// Informace o listu EXPR_ID (promenna) nebo EXPR_CALL (uzivatelska funkce)
typedef struct {
  IrOperand op;            // Operand promenne; u funkce nepouzit
  DataType type;           // Typ promenne nebo navratovy typ funkce
  const DataType *params;  // Typy parametru funkce; NULL = nezname
  size_t param_count;      // Pocet parametru funkce
} IrSym;

// Najde promennou nebo funkci listu; vraci ERR_OK nebo ERR_SEM_DEF
typedef int (*IrResolve)(void *ctx, const ExprNode *leaf, IrSym *out);

// Kontext generatoru vyrazu
typedef struct {
  IrProgram *prog;
  IrResolve resolve;
  void *ctx; // Libovolna data pro callback
} IrGen;

// Prevede operand na typ want (Int -> Double); jinak pri neshode typu
// vraci ERR_SEM_TYPE. TYPE_UNKNOWN = bez konverze.
int ir_gen_convert(IrGen *g, IrOperand *op, DataType *type, DataType want);

// Prelozi cely program (vsechny funkce a start programu) do mezikodu
int ir_gen_program(const Program *src, IrProgram *prog);

// Prelozi vyraz; *out je operand s vysledkem (konstanta, promenna nebo
// docasna promenna), *out_type jeho typ. Operand muze ukazovat do stromu,
// pouzijte ho tedy pred uvolnenim stromu (ir_emit si ho zkopiruje).
// Vraci ERR_OK, ERR_SEM_TYPE (nekompatibilni typy) nebo ERR_INTERNAL.
int ir_gen_expr(IrGen *g, const ExprNode *e, IrOperand *out,
                DataType *out_type);

// Prelozi podminku if/while: skoci na false_label, pokud NEplati.
int ir_gen_cond(IrGen *g, const ExprNode *e, IrOperand false_label);

#endif // IR_GEN_H
