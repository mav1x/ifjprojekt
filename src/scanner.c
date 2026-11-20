/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Lucas Neuman (xneumal00)
 */


#include "scanner.h"
#include "error.h"
#include <stdlib.h>
#include <string.h>

#define INITIAL_BUF_CAP 64


typedef struct {
    char *data;      // Ukazatel na pole znaku
    size_t len;      // Aktualni pocet ulozenych znaku (bez '\0')
    size_t cap;      // Aktualni alokovana kapacita v bytech
} DynBuffer;

static FILE *src_file = NULL;
static DynBuffer lex_buf = {NULL, 0, 0};
static int current_line = 1;

// Inicializace dynamickeho bufferu
static int buf_init(void) {
    lex_buf.data = (char *)malloc(INITIAL_BUF_CAP);
    if (lex_buf.data == NULL) {
        return ERR_INTERNAL;
    }
    lex_buf.cap = INITIAL_BUF_CAP;
    lex_buf.len = 0;
    lex_buf.data[0] = '\0';
    return ERR_OK;
}

// Vycisteni bufferu pred ctenim noveho tokenu
static void buf_clear(void) {
    lex_buf.len = 0;
    if (lex_buf.data != NULL) {
        lex_buf.data[0] = '\0';
    }
}

static int buf_append(char c) {
    // +1 pro ukoncovaci nulu '\0'
    if (lex_buf.len + 1 >= lex_buf.cap) {
        size_t new_cap = lex_buf.cap * 2;
        char *new_data = (char *)realloc(lex_buf.data, new_cap);
        if (new_data == NULL) {
            return ERR_INTERNAL;
        }
        lex_buf.data = new_data;
        lex_buf.cap = new_cap;
    }
    lex_buf.data[lex_buf.len++] = c;
    lex_buf.data[lex_buf.len] = '\0';
    return ERR_OK;
}

static char *buf_to_string(void) {
    char *copy = (char *)malloc(lex_buf.len + 1);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, lex_buf.data, lex_buf.len + 1);
    return copy;
}

// Uvolneni bufferu pri ukonceni skeneru
static void buf_free(void) {
    free(lex_buf.data);
    lex_buf.data = NULL;
    lex_buf.len = 0;
    lex_buf.cap = 0;
}



#define MAX_INDENT_DEPTH 256

// Stavove promenne pro odsazeni a zavorky
static int indent_stack[MAX_INDENT_DEPTH]; // Zasobnik urovni odsazeni (pocet mezer)
static int indent_top = 0;                 // Index vrcholu zasobniku (zacina na 0)
static int pending_dedents = 0;            // Pocet TOKEN_DEDENT, ktere cekaji na odeslani
static bool at_line_start = true;          // Jsme na zacatku noveho fyzickeho radku?
static int paren_depth = 0;                // Hloubka zanoreni kulatych zavorek (...)
static bool eof_dedents_done = false;      // Uz jsme na konci souboru uzavreli vsechny bloky?

// Precte dalsi znak ze vstupu a aktualizuje cislo radku
static int read_char(void) {
    int c = fgetc(src_file);
    if (c == '\n') {
        current_line++;
    }
    return c;
}

static void unread_char(int c) {
    if (c == EOF) {
        return;
    }
    if (c == '\n') {
        current_line--;
    }
    ungetc(c, src_file);
}

// Inicializace skeneru
int scanner_init(FILE *source) {
    if (source == NULL) {
        return ERR_INTERNAL;
    }
    src_file = source;
    current_line = 1;
    indent_stack[0] = 0;
    indent_top = 0;
    pending_dedents = 0;
    at_line_start = true;
    paren_depth = 0;
    eof_dedents_done = false;
    return buf_init();
}

void scanner_free(void) {
    buf_free();
    src_file = NULL;
}

void token_free(Token *token) {
    if (token == NULL) {
        return;
    }
    if (token->type == TOKEN_ID || token->type == TOKEN_STRING) {
        free(token->value.str_val);
        token->value.str_val = NULL;
    }
}