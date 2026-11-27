/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "emit.h"
#include "error.h"
#include "gen_func.h"
#include "parser.h"
#include "scanner.h"
#include <stdio.h>
#include <stdlib.h>

static const char *error_name(int err) {
  switch (err) {
  case ERR_LEX:
    return "lexikalni chyba";
  case ERR_SYNTAX:
    return "syntakticka chyba";
  case ERR_SEM_DEF:
    return "nedefinovana funkce, promenna nebo chybejici @main";
  case ERR_SEM_REDEF:
    return "redefinice funkce nebo promenne";
  case ERR_SEM_PARAM:
    return "spatny pocet nebo typ argumentu";
  case ERR_SEM_TYPE:
    return "chyba typove kompatibility";
  case ERR_SEM_CONST:
    return "zapis do nemodifikovatelne promenne";
  case ERR_SEM_OTHER:
    return "semanticka chyba";
  default:
    return "interni chyba prekladace";
  }
}

// Zdrojovy kod IFJ26 ze stdin, cilovy kod IFJcode26 na stdout.
// Kod se vypise jen pri uspechu, chybova hlaseni jdou na stderr.
int main(void) {
  Program *prog = NULL;
  int err = scanner_init(stdin);
  if (err == ERR_OK) {
    err = parse_program(&prog);
  }
  if (err == ERR_OK) {
    err = emit_init();
  }
  if (err == ERR_OK) {
    err = gen_program(prog);
  }
  if (err == ERR_OK) {
    err = emit_flush(stdout);
  }

  if (err != ERR_OK) {
    fprintf(stderr, "ifj26: %s (kod %d)\n", error_name(err), err);
  }
  emit_free();
  if (prog != NULL) {
    program_free(prog);
    free(prog);
  }
  scanner_free();
  return err;
}
