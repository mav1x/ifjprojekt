/**
- Projekt: Implementace prekladace imperativniho jazyka IFJ26
- Autor: Lucas Neuman (xneumal00)
- Poznamka: Casti kodu, nazvy promennych, komentare a opravy chyb (bugfixing)
- byly vytvoreny s asistenci AI (Gemini).
 */

#ifndef SCANNER_H
#define SCANNER_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef enum {
  // Klicova slova
  TOKEN_KW_DEF,
  TOKEN_KW_DO,
  TOKEN_KW_DOUBLE,
  TOKEN_KW_ELSE,
  TOKEN_KW_IF,
  TOKEN_KW_IMPORT,
  TOKEN_KW_INT,
  TOKEN_KW_RETURN,
  TOKEN_KW_STRING,
  TOKEN_KW_THEN,
  TOKEN_KW_UNIT,
  TOKEN_KW_VAL,
  TOKEN_KW_VAR,
  TOKEN_KW_WHILE,

  // Identifikatory a literaly
  TOKEN_ID,
  TOKEN_INT,
  TOKEN_DOUBLE,
  TOKEN_STRING,

  // Operatory a oddelovace
  TOKEN_PLUS,      // +
  TOKEN_MINUS,     // -
  TOKEN_MUL,       // *
  TOKEN_DIV,       // /
  TOKEN_ASSIGN,    // =
  TOKEN_EQ,        // ==
  TOKEN_NEQ,       // !=
  TOKEN_LT,        // <
  TOKEN_LTE,       // <=
  TOKEN_GT,        // >
  TOKEN_GTE,       // >=
  TOKEN_LPAREN,    // (
  TOKEN_RPAREN,    // )
  TOKEN_COLON,     // :
  TOKEN_COMMA,     // ,
  TOKEN_SEMICOLON, // ;
  TOKEN_DOT,       // .
  TOKEN_AT_MAIN,   // @main

  // Odsazeni a konec radku / souboru
  TOKEN_EOL,
  TOKEN_INDENT,
  TOKEN_DEDENT,
  TOKEN_EOF
} TokenType;

typedef union {
  int64_t int_val;
  double double_val;
  char *str_val;
} TokenValue;

typedef struct {
  TokenType type;
  TokenValue value;
  int line;
  bool had_eol_before; // true, pokud pred timto tokenem byl konec radku (i
                       // uvnitr zavorek)
} Token;

int scanner_init(FILE *source);
void scanner_free(void);
int get_next_token(Token *token);
void token_free(Token *token);

void scanner_unget_token(Token token);

#endif // SCANNER_H