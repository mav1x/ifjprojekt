/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Lucas Neuman (xneumal00)
 */

#ifndef ERROR_H
#define ERROR_H

#define ERR_OK 0          // Preklad probehl bez chyb
#define ERR_LEX 1         // Chyba v ramci lexikalni analyzy
#define ERR_SYNTAX 2      // Chyba v ramci syntakticke analyzy
#define ERR_SEM_DEF 3     // Nedefinovana funkce, promenna, typ nebo chybejici @main
#define ERR_SEM_REDEF 4   // Nepovolena redefinice funkce, promenne, typu nebo vice @main
#define ERR_SEM_PARAM 5   // Nespravny pocet/typ argumentu nebo parametry u @main
#define ERR_SEM_TYPE 6    // Chyba typove kompatibility nebo odvozeni typu
#define ERR_SEM_CONST 7   // Pokus o zapis do nemodifikovatelne promenne (val) ci parametru
#define ERR_SEM_OTHER 10  // Ostatni semanticke chyby (napr. nepovoleny return)
#define ERR_INTERNAL 99   // Interni chyba prekladace (napr. selhani malloc)

#endif // ERROR_H