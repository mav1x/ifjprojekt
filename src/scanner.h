/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Lucas Neuman (xneumal00)
 */

#ifndef SCANNER_H
#define SCANNER_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef enum {
    // Specialni tokeny a struktura odsazenych bloku
    TOKEN_EOF,          // Konec souboru
    TOKEN_EOL,          // Konec logickeho radku
    TOKEN_INDENT,       // Zvetseni odsazeni (zacatek bloku)
    TOKEN_DEDENT,       // Zmenseni odsazeni (konec bloku)

    // Identifikatory a literaly
    TOKEN_ID,           // Identifikator (napr. foo, _bar)
    TOKEN_INT,          // Celociselny literal (napr. 42, 1_000)
    TOKEN_DOUBLE,       // Desetinny literal (napr. 3.14, 1e-5)
    TOKEN_STRING,       // Retezcovy literal ("..." nebo """...""")
    TOKEN_UNIT,         // Literal ()

    // Klicova slova zakladniho zadani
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

    // Anotace
    TOKEN_AT_MAIN,      // @main

    // Operatory a oddelovace
    TOKEN_PLUS,         // +
    TOKEN_MINUS,        // -
    TOKEN_MUL,          // *
    TOKEN_DIV,          // /
    TOKEN_ASSIGN,       // =
    TOKEN_EQ,           // ==
    TOKEN_NEQ,          // !=
    TOKEN_LT,           // <
    TOKEN_LTE,          // <=
    TOKEN_GT,           // >
    TOKEN_GTE,          // >=
    TOKEN_LPAREN,       // (
    TOKEN_RPAREN,       // )
    TOKEN_COLON,        // :
    TOKEN_COMMA,        // ,
    TOKEN_SEMICOLON,    // ;
    TOKEN_DOT           // . (pro prolog import ifj26.*)
} TokenType;

typedef union {
    int64_t int_val;    // Hodnota pro TOKEN_INT
    double double_val;  // Hodnota pro TOKEN_DOUBLE
    char *str_val;      // Dynamicky alokovany retezec pro TOKEN_ID a TOKEN_STRING
} TokenValue;

typedef struct {
    TokenType type;     // Typ tokenu
    TokenValue value;   // Hodnota tokenu (pokud nejakou nese)
    int line;           // Cislo radku ve zdrojovem kodu (pro ladeni)
} Token;

// Inicializace skeneru a uvolneni jeho zdroju
int scanner_init(FILE *source);
void scanner_free(void);

// Nacte dalsi token do struktury *token. Vraci ERR_OK, ERR_LEX nebo ERR_INTERNAL.
int get_next_token(Token *token);

// Uvolni dynamicky alokovany retezec uvnitr tokenu
void token_free(Token *token);

#endif // SCANNER_H