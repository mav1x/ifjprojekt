/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef SEM_PASS_H
#define SEM_PASS_H

#include "stmt.h"

// Semanticka analyza celeho AST pomoci semantic.c (tabulka symbolu).
// Doplni odvozene navratove typy funkci bez anotace (FuncDef.ret_type).
// Vraci ERR_OK nebo kod chyby 3-7, 10, 99.
int sem_analyze(Program *prog);

#endif // SEM_PASS_H
