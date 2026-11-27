/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Lucas Neuman (xneumal00)
 * Poznamka: Nazvy promennych, komentare a opravy chyb (bugfixing) byly
 * vytvoreny s asistenci AI (Gemini).
 */

#ifndef PARSER_H
#define PARSER_H

#include "stmt.h"

// Spusti syntaktickou analyzu (rekurzivni sestup) a sestavi AST programu
int parse_program(Program **out_prog);

#endif // PARSER_H