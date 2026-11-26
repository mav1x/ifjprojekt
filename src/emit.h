/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef EMIT_H
#define EMIT_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#if defined(__GNUC__) || defined(__clang__)
#define EMIT_PRINTF_FMT(fmt_idx, arg_idx)                                     \
  __attribute__((format(printf, fmt_idx, arg_idx)))
#else
#define EMIT_PRINTF_FMT(fmt_idx, arg_idx)
#endif

// Sekce vystupniho bufferu (vypisuji se v tomto poradi)
typedef enum {
  EMIT_SEC_GLOBALS, // Definice globalnich promennych (provedou se prvni)
  EMIT_SEC_MAIN,    // Hlavni kod programu
  EMIT_SEC_FUNCS,   // Uzivatelske funkce vypsane za hlavnim kodem
  EMIT_SEC_HELPERS, // Pomocne funkce vestavenych funkci (napr. subStr)
  EMIT_SEC_COUNT
} EmitSection;

// Sprava vystupu
int emit_init(void);
void emit_free(void);
void emit_set_section(EmitSection sec);
EmitSection emit_get_section(void);

// Prida jeden radek (instrukci) do aktivni sekce, '\n' se doplni sam
int emit(const char *fmt, ...) EMIT_PRINTF_FMT(1, 2);

// Vrati ERR_INTERNAL, pokud nektere predchozi volani selhalo
int emit_status(void);

// Vypise hlavicku .IFJcode26 a vsechny sekce; pri predchozi chybe nic
int emit_flush(FILE *out);

// Formatovani operandu; vraci retezec alokovany pres malloc (NULL pri chybe)
char *op_int(int64_t value);
char *op_float(double value);
char *op_bool(bool value);
char *op_nil(void);
char *op_string(const char *value);
char *op_var(const char *frame, const char *name);

// Vrati nove unikatni navesti ve tvaru $$<hint>_<cislo>
char *label_new(const char *hint);

#endif // EMIT_H
