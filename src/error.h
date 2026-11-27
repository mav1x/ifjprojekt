/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Lucas Neuman (xneumal00)
 * Poznamka: Nazvy konstant, komentare a opravy chyb (bugfixing) byly vytvoreny
 * s asistenci AI (Gemini).
 */

#ifndef ERROR_H
#define ERROR_H

#define ERR_OK 0        // Preklad probehl bez chyb
#define ERR_LEX 1       // Chyba lexikalni analyzy
#define ERR_SYNTAX 2    // Chyba syntakticke analyzy
#define ERR_SEM_DEF 3   // Nedefinovana funkce/promenna/typ nebo chybejici @main
#define ERR_SEM_REDEF 4 // Redefinice funkce/promenne/typu nebo vice @main
#define ERR_SEM_PARAM 5 // Spatny pocet/typ argumentu nebo parametry u @main
#define ERR_SEM_TYPE 6  // Chyba typove kompatibility
#define ERR_SEM_CONST 7 // Zapis do nemodifikovatelne promenne (val)
#define ERR_SEM_OTHER 10 // Ostatni semanticke chyby
#define ERR_INTERNAL 99  // Interni chyba prekladace

#endif // ERROR_H