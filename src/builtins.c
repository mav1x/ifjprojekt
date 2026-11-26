/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "builtins.h"
#include "error.h"
#include <string.h>

// Tabulka signatur, indexovana hodnotou BuiltinId
static const BuiltinInfo builtin_table[BUILTIN_COUNT] = {
    {BUILTIN_PRINT, "print", TYPE_UNIT, 1, {TYPE_UNKNOWN}},
    {BUILTIN_READ_LINE, "readLine", TYPE_STRING, 0, {0}},
    {BUILTIN_READ_INT, "readInt", TYPE_INT, 0, {0}},
    {BUILTIN_READ_DOUBLE, "readDouble", TYPE_DOUBLE, 0, {0}},
    {BUILTIN_TO_STR, "toStr", TYPE_STRING, 1, {TYPE_UNKNOWN}},
    {BUILTIN_TO_INT, "toInt", TYPE_INT, 1, {TYPE_DOUBLE}},
    {BUILTIN_STR_LENGTH, "strLength", TYPE_INT, 1, {TYPE_STRING}},
    {BUILTIN_SUB_STR,
     "subStr",
     TYPE_STRING,
     3,
     {TYPE_STRING, TYPE_INT, TYPE_INT}},
    {BUILTIN_ORD, "ord", TYPE_INT, 2, {TYPE_STRING, TYPE_INT}},
    {BUILTIN_CHR, "chr", TYPE_STRING, 1, {TYPE_INT}},
};

const BuiltinInfo *builtin_find(const char *name) {
  if (name == NULL) {
    return NULL;
  }
  for (int i = 0; i < BUILTIN_COUNT; i++) {
    if (strcmp(builtin_table[i].name, name) == 0) {
      return &builtin_table[i];
    }
  }
  return NULL;
}

const BuiltinInfo *builtin_get(BuiltinId id) {
  if (id < 0 || id >= BUILTIN_COUNT) {
    return NULL;
  }
  return &builtin_table[id];
}

// Any prijme cokoliv; jedina implicitni konverze IFJ26 je Int -> Double
bool builtin_param_accepts(DataType param, DataType arg) {
  return param == TYPE_UNKNOWN || param == arg ||
         (param == TYPE_DOUBLE && arg == TYPE_INT);
}

int builtin_check_args(const BuiltinInfo *info, const DataType *arg_types,
                       size_t arg_count) {
  if (info == NULL || arg_count != info->param_count) {
    return ERR_SEM_PARAM;
  }
  for (size_t i = 0; i < arg_count; i++) {
    if (!builtin_param_accepts(info->params[i], arg_types[i])) {
      return ERR_SEM_PARAM;
    }
  }
  return ERR_OK;
}
