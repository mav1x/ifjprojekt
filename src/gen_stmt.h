/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef GEN_STMT_H
#define GEN_STMT_H

#include "datatype.h"
#include "gen_term.h"
#include "stmt.h"

// Vygeneruje volani uzivatelske funkce a vysledek ulozi do dest
// (NULL -> zahodi); argumenty se prevadi resolverem volajiciho (resolve,
// rctx); *ret_type = navratovy typ funkce
typedef int (*UserCallGen)(void *ctx, const ExprNode *call,
                           VarResolver resolve, void *rctx, const char *dest,
                           DataType *ret_type);

// Nastaveni generovani tela funkce (dodava generator funkci)
typedef struct {
  VarResolver outer;     // Promenne mimo telo (parametry); NULL = zadne
  void *outer_ctx;
  UserCallGen user_call; // NULL = volani uzivatelskych funkci nejde
  void *user_ctx;
  const char *ret_dest;  // Cil navratove hodnoty; NULL = zahodit
  DataType ret_type;     // Navratovy typ; TYPE_UNKNOWN = bez konverze
  const char *ret_label; // Navesti konce funkce pro return; NULL = zakazan
} BodyConfig;

// Vynuluje stav generatoru; volat po emit_init()
void gen_stmt_init(void);

// Vygeneruje telo funkce. Lokalni promenne jsou v LF (ramec vytvori
// volajici) a jejich DEFVAR se presune na zacatek tela. Hodnota posledniho
// prikazu (nebo () ) se ulozi do ret_dest; navesti ret_label vlozi volajici.
int gen_body(const Block *body, const BodyConfig *cfg);

#endif // GEN_STMT_H
