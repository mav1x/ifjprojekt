/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef GEN_BUILTINS_H
#define GEN_BUILTINS_H

#include "builtins.h"
#include "datatype.h"
#include <stddef.h>

// Argument volani vestavene funkce
typedef struct {
  const char *op; // Operand IFJcode26 (napr. "LF@x", "int@5")
  DataType type;  // Staticky typ; TYPE_UNKNOWN = neznamy, rozhodne se za behu
} BuiltinArg;

// Vynuluje stav generatoru; volat po emit_init() pred prvnim volanim
void gen_builtins_init(void);

// Vygeneruje volani vestavene funkce a vysledek ulozi do dest
// (dest == NULL -> vysledek se zahodi). Hodnota Unit je nil@nil.
// Vraci ERR_OK nebo ERR_INTERNAL.
int gen_builtin_call(BuiltinId id, const BuiltinArg *args, size_t arg_count,
                     const char *dest);

#endif // GEN_BUILTINS_H
