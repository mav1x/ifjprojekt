/**
 * Autor: Martin Mika (xmikama00)
 *
 * [AI] Pri vytvareni tohoto souboru byla vyuzita AI (Claude - Opus 5.5) - debugging, komentare, ruzna konzultace k reseni problemu.
 */

#ifndef IR_H
#define IR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// Druh operandu ctverice
typedef enum {
  IR_OPD_NONE,   // Operand se nepouziva
  IR_OPD_VAR,    // Promenna zdrojoveho programu (jmeno uz unikatni, LF@)
  IR_OPD_TEMP,   // Docasna promenna generovana prekladacem (%t<id>)
  IR_OPD_INT,    // Konstanta Int
  IR_OPD_DOUBLE, // Konstanta Double
  IR_OPD_STRING, // Konstanta String (bez escapovani, to dela az emit)
  IR_OPD_BOOL,   // Konstanta bool (vysledek porovnani)
  IR_OPD_NIL,    // nil@nil (napr. hodnota Unit)
  IR_OPD_LABEL,  // Navesti generovane prekladacem (cislo)
  IR_OPD_FUNC    // Jmeno uzivatelske funkce (navesti funkce)
} IrOperandKind;

typedef struct {
  IrOperandKind kind;
  union {
    int64_t i;  // INT, TEMP (id), LABEL (id)
    double d;   // DOUBLE
    bool b;     // BOOL
    char *s;    // VAR, STRING, FUNC (vlastni kopie, uvolnuje ir_free)
  } val;
} IrOperand;

// Operace ctverice; zapis "res = a1 op a2"
typedef enum {
  IR_NOP, // Prazdna instrukce (optimalizator ji pouziva pro mazani)

  // Presuny a promenne
  IR_DEFVAR, // DEFVAR res
  IR_MOVE,   // res = a1

  // Aritmetika (typy uz rozhodla semantika, operandy jsou stejneho typu)
  IR_ADD,    // res = a1 + a2   (Int nebo Double)
  IR_SUB,    // res = a1 - a2
  IR_MUL,    // res = a1 * a2
  IR_DIV,    // res = a1 / a2   (Double)
  IR_IDIV,   // res = a1 / a2   (Int, zaokrouhleni k nule)
  IR_CONCAT, // res = a1 + a2   (String)

  // Relace a logika (vysledek je bool)
  IR_LT,  // res = a1 < a2
  IR_GT,  // res = a1 > a2
  IR_EQ,  // res = a1 == a2
  IR_NOT, // res = !a1

  // Konverze
  IR_INT2FLOAT, // res = (Double) a1
  IR_FLOAT2INT, // res = (Int) a1

  // Rizeni toku
  IR_LABEL,     // a1 = navesti
  IR_JUMP,      // goto a1
  IR_JUMPIFEQ,  // if (a1 == a2) goto res
  IR_JUMPIFNEQ, // if (a1 != a2) goto res

  // Funkce
  IR_FUNC_BEGIN, // a1 = jmeno funkce; zacatek tela
  IR_FUNC_END,   // konec tela funkce
  IR_PARAM,      // a1 = hodnota dalsiho argumentu (v poradi zleva)
  IR_CALL,       // res = a1(<poslednich a2.i argumentu>); res muze byt NONE
  IR_CALL_BUILTIN, // jako IR_CALL, a1.i = BuiltinId
  IR_RETURN,     // return a1 (NONE = Unit)

  IR_OP_COUNT
} IrOp;

typedef struct {
  IrOp op;
  IrOperand res;
  IrOperand a1;
  IrOperand a2;
  int line; // Radek zdrojoveho programu (pro ladeni), 0 = neznamy
} IrInstr;

// Cely program v mezikodu: posloupnost ctveric
typedef struct {
  IrInstr *code;
  size_t len;
  size_t cap;
  int64_t temp_count;  // Pocet pridelenych docasnych promennych
  int64_t label_count; // Pocet pridelenych navesti
  int error;           // Prvni chyba (ERR_INTERNAL), jinak ERR_OK
} IrProgram;

// Sprava programu
void ir_init(IrProgram *prog);
void ir_free(IrProgram *prog);

// Konstruktory operandu; retezce se pri ir_emit zkopiruji
IrOperand ir_none(void);
IrOperand ir_int(int64_t v);
IrOperand ir_double(double v);
IrOperand ir_bool(bool v);
IrOperand ir_nil(void);
IrOperand ir_string(const char *s);
IrOperand ir_var(const char *name);
IrOperand ir_func(const char *name);

// Nova docasna promenna / nove navesti (operand rovnou pouzitelny)
IrOperand ir_new_temp(IrProgram *prog);
IrOperand ir_new_label(IrProgram *prog);

// Prida ctverici na konec programu; pri chybe nastavi prog->error
int ir_emit(IrProgram *prog, IrOp op, IrOperand res, IrOperand a1,
            IrOperand a2);

// Hluboka kopie a uvolneni operandu (pro optimalizator)
int ir_opd_dup(const IrOperand *src, IrOperand *dst);
void ir_opd_free(IrOperand *o);

// Pomocne predikaty pro optimalizator a generator
bool ir_is_const(const IrOperand *o);
bool ir_opd_equal(const IrOperand *x, const IrOperand *y);

// Textovy vypis mezikodu (ladeni, testy)
void ir_dump(const IrProgram *prog, FILE *out);
const char *ir_op_name(IrOp op);

#endif // IR_H
