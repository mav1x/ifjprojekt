/**
 * @file symtable.h
 * @brief Rozhraní tabulky symbolů postavené nad AVL stromem (vv-BVS).
 *
 * Projekt: IFJ26
 * Autor: Jakub Čížek (xcizekj00)
 * Poznámka: Nástroj generativní AI (Google Gemini) byl využit pro pomoc při
 *           generování dokumentačních komentářů, návrhu jednotkových testů a
 *           konzultaci okrajových případů.
 */

#ifndef SYMTABLE_H
#define SYMTABLE_H

#include <stdbool.h>
#include <stddef.h>

typedef enum {
  TYPE_INT,
  TYPE_DOUBLE,
  TYPE_STRING,
  TYPE_UNIT,
  TYPE_BOOL,
  TYPE_UNKNOWN
} DataType;

typedef enum { SYM_VAR, SYM_FUNC } SymKind;

typedef struct {
  SymKind kind;
  DataType type;         // proměnná: její typ; funkce: návratový typ
  bool is_mutable;       // var = true; val a parametr = false
  bool is_param;         // true pro formální parametr funkce
  int scope_id;          // unikátní ID bloku (pro shadowing v IFJcode26)
  size_t param_count;    // jen funkce: počet parametrů
  DataType *param_types; // jen funkce: dynamické pole typů parametrů
  bool has_explicit_ret; // funkce: návratový typ byl uveden v hlavičce
  bool is_defined;       // funkce: true pokud už byla zpracována její definice
  bool is_builtin;       // funkce: true pro vestavěné funkce IFJ26
  bool is_variadic;      // funkce: true pro print (libovolný počet parametrů)
} Symbol;

typedef struct SymTable SymTable; // vnitřek (kořen BST) je skrytý

/**
 * @brief Vytvoří a inicializuje prázdnou tabulku symbolů.
 * @return Ukazatel na novou tabulku symbolů, nebo NULL při chybě alokace.
 */
SymTable *symtable_create(void);

/**
 * @brief Uvolní tabulku symbolů včetně všech vložených záznamů.
 * @param t Ukazatel na tabulku symbolů.
 */
void symtable_free(SymTable *t);

/**
 * @brief Vloží nový záznam do tabulky symbolů.
 * @param t Ukazatel na tabulku symbolů.
 * @param key Identifikátor proměnné nebo funkce.
 * @param out Výstupní ukazatel na nově vytvořený a nulovaný záznam Symbol.
 * @return ERR_OK (0), ERR_SEM_REDEF (4) při duplicitě, nebo ERR_INTERNAL (99).
 */
int symtable_insert(SymTable *t, const char *key, Symbol **out);

/**
 * @brief Vyhledá záznam podle klíče.
 * @param t Ukazatel na tabulku symbolů.
 * @param key Hledaný identifikátor.
 * @return Ukazatel na Symbol při nálezu, jinak NULL.
 */
Symbol *symtable_find(const SymTable *t, const char *key);

/**
 * @brief Naplní globální tabulku funkcí všemi 10 vestavěnými funkcemi IFJ26.
 * @param global_funcs Ukazatel na globální tabulku funkcí.
 * @return ERR_OK (0) při úspěchu, jinak ERR_INTERNAL (99).
 */
int symtable_init_builtins(SymTable *global_funcs);

#endif // SYMTABLE_H