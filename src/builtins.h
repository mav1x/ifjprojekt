/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef BUILTINS_H
#define BUILTINS_H

#include "datatype.h"
#include <stdbool.h>
#include <stddef.h>

#define BUILTIN_MAX_PARAMS 3

// Vestavene funkce jazyka IFJ26
typedef enum {
  BUILTIN_PRINT,       // print(value: Any): Unit
  BUILTIN_READ_LINE,   // readLine(): String
  BUILTIN_READ_INT,    // readInt(): Int
  BUILTIN_READ_DOUBLE, // readDouble(): Double
  BUILTIN_TO_STR,      // toStr(value: Any): String
  BUILTIN_TO_INT,      // toInt(value: Double): Int
  BUILTIN_STR_LENGTH,  // strLength(value: String): Int
  BUILTIN_SUB_STR,     // subStr(value: String, start: Int, end: Int): String
  BUILTIN_ORD,         // ord(value: String, index: Int): Int
  BUILTIN_CHR,         // chr(code: Int): String
  BUILTIN_COUNT
} BuiltinId;

// Signatura vestavene funkce
typedef struct {
  BuiltinId id;
  const char *name;                     // Jmeno ve zdrojovem kodu IFJ26
  DataType ret_type;                    // Navratovy typ
  size_t param_count;                   // Pocet parametru
  DataType params[BUILTIN_MAX_PARAMS];  // Typy parametru
} BuiltinInfo;

// Najde vestavenou funkci podle jmena; NULL, pokud o vestavenou nejde
const BuiltinInfo *builtin_find(const char *name);

// Vrati signaturu podle id; NULL pro neplatne id
const BuiltinInfo *builtin_get(BuiltinId id);

// Je hodnota typu arg prijatelna pro parametr typu param?
bool builtin_param_accepts(DataType param, DataType arg);

// Zkontroluje pocet a typy argumentu volani; ERR_OK nebo ERR_SEM_PARAM
int builtin_check_args(const BuiltinInfo *info, const DataType *arg_types,
                       size_t arg_count);

#endif // BUILTINS_H
