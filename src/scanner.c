/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Lucas Neuman (xneumal00)
 */

#include "scanner.h"
#include "error.h"
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_BUF_CAP 64

typedef struct {
  char *data; // Ukazatel na pole znaku
  size_t len; // Aktualni pocet ulozenych znaku (bez '\0')
  size_t cap; // Aktualni alokovana kapacita v bytech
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
static int
    indent_stack[MAX_INDENT_DEPTH]; // Zasobnik urovni odsazeni (pocet mezer)
static int indent_top = 0;          // Index vrcholu zasobniku (zacina na 0)
static int pending_dedents = 0; // Pocet TOKEN_DEDENT, ktere cekaji na odeslani
static bool at_line_start = true; // Jsme na zacatku noveho fyzickeho radku?
static int paren_depth = 0;       // Hloubka zanoreni kulatych zavorek (...)
static bool eof_dedents_done =
    false; // Uz jsme na konci souboru uzavreli vsechny bloky?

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

typedef struct {
  const char *word;
  TokenType type;
} KeywordEntry;

static const KeywordEntry keywords[] = {
    {"def", TOKEN_KW_DEF},       {"do", TOKEN_KW_DO},
    {"Double", TOKEN_KW_DOUBLE}, {"else", TOKEN_KW_ELSE},
    {"if", TOKEN_KW_IF},         {"import", TOKEN_KW_IMPORT},
    {"Int", TOKEN_KW_INT},       {"return", TOKEN_KW_RETURN},
    {"String", TOKEN_KW_STRING}, {"then", TOKEN_KW_THEN},
    {"Unit", TOKEN_KW_UNIT},     {"val", TOKEN_KW_VAL},
    {"var", TOKEN_KW_VAR},       {"while", TOKEN_KW_WHILE}};

#define KEYWORDS_COUNT (sizeof(keywords) / sizeof(keywords[0]))

static TokenType check_keyword(const char *str) {
  for (size_t i = 0; i < KEYWORDS_COUNT; i++) {
    if (strcmp(str, keywords[i].word) == 0) {
      return keywords[i].type;
    }
  }
  return TOKEN_ID;
}

// Zpracovani jednoho radkoveho retezce "..."
static int read_string(Token *token) {
  buf_clear();
  while (true) {
    int c = read_char();
    if (c == EOF || c == '\n' || c == '\r') {
      return ERR_LEX;
    }
    if (c == '"') {
      char *str = buf_to_string();
      if (str == NULL) {
        return ERR_INTERNAL;
      }
      token->type = TOKEN_STRING;
      token->value.str_val = str;
      return ERR_OK;
    }
    if (c == '\\') {
      int esc = read_char();
      char real_char;
      switch (esc) {
      case '\\':
        real_char = '\\';
        break;
      case '"':
        real_char = '"';
        break;
      case 'n':
        real_char = '\n';
        break;
      case 'r':
        real_char = '\r';
        break;
      case 't':
        real_char = '\t';
        break;
      default:
        return ERR_LEX;
      }
      if (buf_append(real_char) != ERR_OK) {
        return ERR_INTERNAL;
      }
    } else {
      if (buf_append((char)c) != ERR_OK) {
        return ERR_INTERNAL;
      }
    }
  }
}

// Zpracovani viceradkoveho retezce """..."""
static int read_multiline_string(Token *token) {
  buf_clear();
  int quote_count = 0;
  while (true) {
    int c = read_char();
    if (c == EOF) {
      return ERR_LEX;
    }
    if (c == '"') {
      quote_count++;
      if (quote_count == 3) {
        char *str = buf_to_string();
        if (str == NULL) {
          return ERR_INTERNAL;
        }
        token->type = TOKEN_STRING;
        token->value.str_val = str;
        return ERR_OK;
      }
    } else {
      while (quote_count > 0) {
        if (buf_append('"') != ERR_OK) {
          return ERR_INTERNAL;
        }
        quote_count--;
      }
      if (buf_append((char)c) != ERR_OK) {
        return ERR_INTERNAL;
      }
    }
  }
}

static int scan_identifier(int c, Token *token) {
  buf_clear();
  if (buf_append((char)c) != ERR_OK) {
    return ERR_INTERNAL;
  }

  while ((c = read_char()) != EOF && (isalnum((unsigned char)c) || c == '_')) {
    if (buf_append((char)c) != ERR_OK) {
      return ERR_INTERNAL;
    }
  }
  unread_char(c);

  if (lex_buf.len == 1 && lex_buf.data[0] == '_') {
    return ERR_LEX;
  }

  TokenType kw_type = check_keyword(lex_buf.data);
  token->type = kw_type;
  if (kw_type == TOKEN_ID) {
    token->value.str_val = buf_to_string();
    if (token->value.str_val == NULL) {
      return ERR_INTERNAL;
    }
  }
  return ERR_OK;
}

typedef enum {
  NUM_INT,       // Cela cast
  NUM_DOT_START, // Uvodni tecka (.5)
  NUM_FRAC,      // Desetinna cast
  NUM_EXP_SIGN,  // Znamenko exponentu (e+/e-)
  NUM_EXP_FIRST, // Prvni cislice exponentu
  NUM_EXP        // Dalsi cislice exponentu
} NumState;

static int scan_number(int c, Token *token) {
  buf_clear();
  bool is_double = false;
  bool starts_with_zero = false;
  bool last_underscore = false;
  NumState state = NUM_INT;

  if (c == '.') {
    is_double = true;
    state = NUM_DOT_START;
    if (buf_append('.') != ERR_OK)
      return ERR_INTERNAL;
  } else {
    if (c == '0') {
      starts_with_zero = true;
    }
    if (buf_append((char)c) != ERR_OK)
      return ERR_INTERNAL;
  }

  while ((c = read_char()) != EOF) {
    if (isdigit((unsigned char)c)) {
      if (state == NUM_INT && starts_with_zero && !is_double &&
          lex_buf.len == 1) {
        return ERR_LEX;
      }
      last_underscore = false;
      if (state == NUM_DOT_START) {
        state = NUM_FRAC;
      } else if (state == NUM_EXP_SIGN || state == NUM_EXP_FIRST) {
        state = NUM_EXP;
      }
      if (buf_append((char)c) != ERR_OK)
        return ERR_INTERNAL;

    } else if (c == '_') {
      if (last_underscore || state == NUM_DOT_START || state == NUM_EXP_SIGN ||
          state == NUM_EXP_FIRST) {
        return ERR_LEX;
      }
      if (state == NUM_INT && starts_with_zero && lex_buf.len == 1) {
        return ERR_LEX;
      }
      last_underscore = true;

    } else if (c == '.') {
      if (state != NUM_INT || last_underscore) {
        return ERR_LEX;
      }
      is_double = true;
      state = NUM_FRAC;
      if (buf_append('.') != ERR_OK)
        return ERR_INTERNAL;

    } else if (c == 'e' || c == 'E') {
      if ((state != NUM_INT && state != NUM_FRAC) || last_underscore ||
          state == NUM_DOT_START) {
        return ERR_LEX;
      }
      is_double = true;
      state = NUM_EXP_SIGN;
      if (buf_append('e') != ERR_OK)
        return ERR_INTERNAL;

    } else if (c == '+' || c == '-') {
      if (state == NUM_EXP_SIGN) {
        state = NUM_EXP_FIRST;
        if (buf_append((char)c) != ERR_OK)
          return ERR_INTERNAL;
      } else {
        unread_char(c);
        break;
      }

    } else if (c == 'd' || c == 'D') {
      if ((state != NUM_INT && state != NUM_FRAC && state != NUM_EXP) ||
          last_underscore) {
        return ERR_LEX;
      }
      is_double = true;
      break;

    } else {
      unread_char(c);
      break;
    }
  }

  if (last_underscore || state == NUM_DOT_START || state == NUM_EXP_SIGN ||
      state == NUM_EXP_FIRST) {
    return ERR_LEX;
  }

  int next_c = read_char();
  if (next_c != EOF && (isalnum((unsigned char)next_c) || next_c == '_')) {
    return ERR_LEX;
  }
  unread_char(next_c);

  errno = 0;
  char *endptr = NULL;
  if (is_double) {
    token->type = TOKEN_DOUBLE;
    token->value.double_val = strtod(lex_buf.data, &endptr);
    if (endptr == lex_buf.data || *endptr != '\0') {
      return ERR_LEX;
    }
  } else {
    token->type = TOKEN_INT;
    token->value.int_val = strtoll(lex_buf.data, &endptr, 10);
    if (endptr == lex_buf.data || *endptr != '\0' || errno == ERANGE) {
      return ERR_LEX;
    }
  }

  return ERR_OK;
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