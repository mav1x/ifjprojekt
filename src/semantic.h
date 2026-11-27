/**
 * @file semantic.h
 * @brief Rozhraní sémantického analyzátoru pro překladač jazyka IFJ26.
 *
 * Projekt: IFJ26
 * Autor: Jakub Čížek (xcizekj00)
 * Poznámka: Nástroj generativní AI (Google Gemini) byl využit pro pomoc při
 *           generování dokumentačních komentářů, návrhu jednotkových testů a
 *           konzultaci okrajových případů.
 */

#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "symtable.h"
#include "psa.h"
#include <stdbool.h>
#include <stddef.h>

typedef struct SemanticContext SemanticContext;

/**
 * @brief Vytvoří a inicializuje kontext sémantické analýzy (včetně vestavěných
 * funkcí).
 * @return Ukazatel na kontext, nebo NULL při chybě alokace.
 */
SemanticContext *sem_create(void);

/**
 * @brief Uvolní veškerou paměť kontextu sémantické analýzy.
 * @param ctx Kontext sémantického analyzátoru.
 */
void sem_free(SemanticContext *ctx);

/**
 * @brief Otevře nový lokální rozsah platnosti (tělo funkce, if, else, while).
 * @param ctx Kontext sémantického analyzátoru.
 * @return ERR_OK nebo ERR_INTERNAL.
 */
int sem_enter_scope(SemanticContext *ctx);

/**
 * @brief Uzavře aktuální lokální rozsah platnosti.
 * @param ctx Kontext sémantického analyzátoru.
 */
void sem_leave_scope(SemanticContext *ctx);

/**
 * @brief Zkontroluje strom výrazu z PSA a určí jeho výsledný datový typ.
 * @param ctx Kontext sémantického analyzátoru.
 * @param expr Kořen stromu výrazu.
 * @param out_type Výstupní datový typ výrazu (může být NULL).
 * @return ERR_OK nebo příslušný chybový kód (3, 5, 6, 99).
 */
int sem_check_expr(SemanticContext *ctx, const ExprNode *expr,
                   DataType *out_type);

/**
 * @brief Zpracuje deklaraci proměnné (val / var).
 * @param ctx Kontext sémantického analyzátoru.
 * @param name Identifikátor proměnné.
 * @param is_mutable true pro var, false pro val.
 * @param annotated_type Explicitní typ z anotace, nebo TYPE_UNKNOWN pokud
 * chybí.
 * @param init_expr Inicializační výraz (v IFJ26 povinný).
 * @param out_sym Volitelný výstupní ukazatel na vložený symbol (např. kvůli
 * scope_id).
 * @return ERR_OK nebo příslušný chybový kód (3, 4, 5, 6, 99).
 */
int sem_var_decl(SemanticContext *ctx, const char *name, bool is_mutable,
                 DataType annotated_type, const ExprNode *init_expr,
                 Symbol **out_sym);

/**
 * @brief Zpracuje přiřazení do existující proměnné (id = expr).
 * @param ctx Kontext sémantického analyzátoru.
 * @param name Identifikátor proměnné.
 * @param rhs_expr Výraz na pravé straně přiřazení.
 * @param out_sym Volitelný výstupní ukazatel na nalezený symbol.
 * @return ERR_OK nebo příslušný chybový kód (3, 5, 6, 7, 99).
 */
int sem_assign(SemanticContext *ctx, const char *name, const ExprNode *rhs_expr,
               Symbol **out_sym);

/**
 * @brief Ověří, že výraz podmínky (v if nebo while) má typ Bool.
 * @param ctx Kontext sémantického analyzátoru.
 * @param cond_expr Strom výrazu podmínky.
 * @return ERR_OK nebo příslušný chybový kód (3, 5, 6, 99).
 */
int sem_check_condition(SemanticContext *ctx, const ExprNode *cond_expr);

/**
 * @brief Předem zaregistruje signaturu funkce, aby šlo zkontrolovat volání
 * funkce definované až níže v souboru (dopředné volání, vzájemná rekurze).
 * Vestavěnou nebo už deklarovanou funkci nemění.
 * @param ctx Kontext sémantického analyzátoru.
 * @param name Název funkce.
 * @param param_types Pole typů parametrů.
 * @param param_count Počet parametrů.
 * @param ret_type Návratový typ, nebo TYPE_UNKNOWN pokud nebyl uveden.
 * @return ERR_OK nebo ERR_INTERNAL.
 */
int sem_func_declare(SemanticContext *ctx, const char *name,
                     const DataType *param_types, size_t param_count,
                     DataType ret_type);

/**
 * @brief Zpracuje hlavičku funkce (def jmeno(parametry): NavratovyTyp) a otevře
 * její scope.
 * @param ctx Kontext sémantického analyzátoru.
 * @param name Název funkce (včetně případného znaku '@').
 * @param param_names Pole názvů parametrů.
 * @param param_types Pole typů parametrů.
 * @param param_count Počet parametrů.
 * @param ret_type Explicitní návratový typ, nebo TYPE_UNKNOWN pokud nebyl
 * uveden.
 * @return ERR_OK nebo příslušný chybový kód (4, 5, 6, 99).
 */
int sem_func_begin(SemanticContext *ctx, const char *name,
                   const char **param_names, const DataType *param_types,
                   size_t param_count, DataType ret_type);

/**
 * @brief Zpracuje příkaz return (s výrazem nebo bez něj).
 * @param ctx Kontext sémantického analyzátoru.
 * @param ret_expr Návratový výraz, nebo NULL pro samostatný 'return'.
 * @return ERR_OK nebo příslušný chybový kód (3, 5, 6, 10, 99).
 */
int sem_check_return(SemanticContext *ctx, const ExprNode *ret_expr);

/**
 * @brief Ukončí tělo aktuální funkce, ověří návratový typ a uzavře její scope.
 * @param ctx Kontext sémantického analyzátoru.
 * @param last_expr_type Typ posledního příkazu/výrazu v těle funkce (TYPE_UNIT
 * pro příkaz/prázdné tělo).
 * @return ERR_OK nebo příslušný chybový kód (6, 99).
 */
int sem_func_end(SemanticContext *ctx, DataType last_expr_type);

/**
 * @brief Zkontroluje samostatné volání funkce jako příkaz (výsledek musí být
 * Unit nebo zahozen).
 * @param ctx Kontext sémantického analyzátoru.
 * @param call_expr Uzel EXPR_CALL.
 * @return ERR_OK nebo příslušný chybový kód (3, 5, 6, 99).
 */
int sem_check_call_stmt(SemanticContext *ctx, const ExprNode *call_expr);

/**
 * @brief Provede závěrečnou kontrolu na konci souboru (existence @main a
 * dopředných volání).
 * @param ctx Kontext sémantického analyzátoru.
 * @return ERR_OK, ERR_SEM_DEF (3), ERR_SEM_PARAM (5), ERR_SEM_TYPE (6), nebo
 * ERR_INTERNAL (99).
 */
int sem_finalize(SemanticContext *ctx);

#endif // SEMANTIC_H