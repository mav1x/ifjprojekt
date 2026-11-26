/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 * Poznamka: Testy byly generovane pomoci AI.
 */

#include "builtins.h"
#include "error.h"
#include <stdio.h>
#include <string.h>

static int failures = 0;
static int checks = 0;

static void check(const char *what, int cond) {
  checks++;
  if (!cond) {
    failures++;
    fprintf(stderr, "FAIL %s\n", what);
  }
}

// Overi, ze funkce existuje a ma ocekavanou signaturu
static void check_sig(const char *name, BuiltinId id, DataType ret,
                      size_t count, const DataType *params) {
  const BuiltinInfo *b = builtin_find(name);
  checks++;
  if (b == NULL) {
    failures++;
    fprintf(stderr, "FAIL %s: nenalezena\n", name);
    return;
  }
  int ok = b->id == id && strcmp(b->name, name) == 0 && b->ret_type == ret &&
           b->param_count == count && builtin_get(id) == b;
  for (size_t i = 0; ok && i < count; i++) {
    ok = b->params[i] == params[i];
  }
  if (!ok) {
    failures++;
    fprintf(stderr, "FAIL %s: spatna signatura\n", name);
  }
}

static void test_signatures(void) {
  const DataType any[] = {TYPE_UNKNOWN};
  const DataType dbl[] = {TYPE_DOUBLE};
  const DataType str[] = {TYPE_STRING};
  const DataType integer[] = {TYPE_INT};
  const DataType sub[] = {TYPE_STRING, TYPE_INT, TYPE_INT};
  const DataType ord[] = {TYPE_STRING, TYPE_INT};

  check_sig("print", BUILTIN_PRINT, TYPE_UNIT, 1, any);
  check_sig("readLine", BUILTIN_READ_LINE, TYPE_STRING, 0, NULL);
  check_sig("readInt", BUILTIN_READ_INT, TYPE_INT, 0, NULL);
  check_sig("readDouble", BUILTIN_READ_DOUBLE, TYPE_DOUBLE, 0, NULL);
  check_sig("toStr", BUILTIN_TO_STR, TYPE_STRING, 1, any);
  check_sig("toInt", BUILTIN_TO_INT, TYPE_INT, 1, dbl);
  check_sig("strLength", BUILTIN_STR_LENGTH, TYPE_INT, 1, str);
  check_sig("subStr", BUILTIN_SUB_STR, TYPE_STRING, 3, sub);
  check_sig("ord", BUILTIN_ORD, TYPE_INT, 2, ord);
  check_sig("chr", BUILTIN_CHR, TYPE_STRING, 1, integer);
}

static void test_lookup(void) {
  check("neznama funkce", builtin_find("foo") == NULL);
  check("velka pismena", builtin_find("Print") == NULL);
  check("prefix ifj26", builtin_find("ifj26.print") == NULL);
  check("prazdne jmeno", builtin_find("") == NULL);
  check("NULL jmeno", builtin_find(NULL) == NULL);
  check("neplatne id", builtin_get(BUILTIN_COUNT) == NULL);
}

static void test_check_args(void) {
  const BuiltinInfo *print = builtin_find("print");
  const BuiltinInfo *sub = builtin_find("subStr");
  const BuiltinInfo *to_int = builtin_find("toInt");
  const BuiltinInfo *read = builtin_find("readInt");

  DataType unit[] = {TYPE_UNIT};
  DataType str[] = {TYPE_STRING};
  DataType integer[] = {TYPE_INT};
  DataType dbl[] = {TYPE_DOUBLE};
  DataType sub_ok[] = {TYPE_STRING, TYPE_INT, TYPE_INT};
  DataType sub_bad[] = {TYPE_STRING, TYPE_DOUBLE, TYPE_INT};

  check("print(Unit)", builtin_check_args(print, unit, 1) == ERR_OK);
  check("print(String)", builtin_check_args(print, str, 1) == ERR_OK);
  check("print()", builtin_check_args(print, NULL, 0) == ERR_SEM_PARAM);
  check("subStr ok", builtin_check_args(sub, sub_ok, 3) == ERR_OK);
  check("subStr spatny typ",
        builtin_check_args(sub, sub_bad, 3) == ERR_SEM_PARAM);
  check("subStr malo argumentu",
        builtin_check_args(sub, sub_ok, 2) == ERR_SEM_PARAM);
  check("toInt(Double)", builtin_check_args(to_int, dbl, 1) == ERR_OK);
  check("toInt(Int) s konverzi Int -> Double",
        builtin_check_args(to_int, integer, 1) == ERR_OK);
  check("toInt(String)", builtin_check_args(to_int, str, 1) == ERR_SEM_PARAM);
  check("subStr(Double misto Int)",
        builtin_check_args(sub, (DataType[]){TYPE_STRING, TYPE_INT,
                                             TYPE_DOUBLE},
                           3) == ERR_SEM_PARAM);
  check("readInt()", builtin_check_args(read, NULL, 0) == ERR_OK);
  check("readInt(Int)",
        builtin_check_args(read, integer, 1) == ERR_SEM_PARAM);
  check("NULL info", builtin_check_args(NULL, NULL, 0) == ERR_SEM_PARAM);
}

int main(void) {
  test_signatures();
  test_lookup();
  test_check_args();

  printf("test_builtins: %d/%d kontrol uspesnych\n", checks - failures,
         checks);
  return failures == 0 ? 0 : 1;
}
