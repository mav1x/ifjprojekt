/**
 * Autor: Martin Mika (xmikama00)
 *
 * [AI] Pri vytvareni tohoto souboru byla vyuzita AI (Claude - Opus 5.5) - debugging, komentare, ruzna konzultace k reseni problemu.
 */

#ifndef OPTIMIZER_H
#define OPTIMIZER_H

#include "ir.h"

// Jednotlive pruchody (lze vypnout napr. pro ladeni)
typedef enum {
  OPT_FOLD = 1 << 0,      // Skladani konstant a algebraicke zjednoduseni
  OPT_PROPAGATE = 1 << 1, // Propagace konstant do docasnych promennych
  OPT_COALESCE = 1 << 2,  // "t = a op b; x = t"  ->  "x = a op b"
  OPT_DEAD = 1 << 3,      // Odstraneni nepouzitych docasnych promennych
  OPT_JUMPS = 1 << 4,     // Skoky na nasledujici instrukci, nedosazitelny kod
  OPT_ALL = 0x1f
} OptFlags;

// Optimalizuje program na miste, dokud se neco meni. Vraci ERR_OK nebo
// ERR_INTERNAL. Predpoklada, ze kazda docasna promenna je prirazena jen
// jednou (to ir_gen zarucuje); pro vicekrat prirazene se neuplatni.
int ir_optimize(IrProgram *prog, unsigned flags);

#endif // OPTIMIZER_H
