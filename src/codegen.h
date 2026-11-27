/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef CODEGEN_H
#define CODEGEN_H

#include "ir.h"

// Prelozi mezikod (vystup ir_gen_program, pripadne po ir_optimize) na
// IFJcode26 do bufferu emit. Volat po emit_init().
//
// Kod pred prvni funkci je start programu (GF), za nim se vlozi EXIT.
// Funkce maji vlastni ramec: parametry LF@%1..n vytvori volajici v TF,
// navratova hodnota je v LF@%retval (volajici ji cte z TF@%retval).
// DEFVAR vsech promennych funkce se presune na jeji zacatek.
int codegen_program(const IrProgram *prog);

#endif // CODEGEN_H
