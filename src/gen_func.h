/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef GEN_FUNC_H
#define GEN_FUNC_H

#include "stmt.h"

// Vygeneruje cely program: start (zavolani funkce @main a EXIT) a vsechny
// funkce. Volat po emit_init(); navratove typy funkci musi byt znamy
// (neuvedene doplni semantika).
//
// Volaci konvence: volajici vytvori TF, argumenty ulozi do TF@%1..n a po
// CALL $$f_<jmeno> precte vysledek z TF@%retval; volany ma parametry
// v LF@%1..n.
int gen_program(const Program *prog);

#endif // GEN_FUNC_H
