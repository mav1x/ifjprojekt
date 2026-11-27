/**
- Projekt: Implementace prekladace imperativniho jazyka IFJ26
- Autor: Lucas Neuman (xneumal00)
* Poznamka: Casti kodu, nazvy promennych, komentare a opravy chyb (bugfixing) byly
 * vytvoreny s asistenci AI (Gemini).
 */

#include "scanner.h"
#include "error.h"
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_BUF_CAP 64
#define MAX_INDENT_DEPTH 256

typedef struct {
  char *data;
  size_t len;
  size_t cap;
} DynBuffer;

static FILE *src_file = NULL;
static DynBuffer lex_buf = {NULL, 0, 0};
static int current_line = 1;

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

static void buf_clear(void) {
  lex_buf.len = 0;
  if (lex_buf.data != NULL) {
    lex_buf.data[0] = '\0';
  }
}

static int buf_append(char c) {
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

static void buf_free(void) {
  free(lex_buf.data);
  lex_buf.data = NULL;
  lex_buf.len = 0;
  lex_buf.cap = 0;
}

// Stavove promenne pro odsazeni a zavorky
static int indent_stack[MAX_INDENT_DEPTH];
static int indent_top = 0;
static int pending_dedents = 0;
static bool at_line_start = true;
static int paren_depth = 0;
static bool eof_dedents_done = false;
static bool saw_eol_since_last_token = false;
static bool has_unget_token = false;
static Token unget_tok;

void scanner_unget_token(Token token) {
  unget_tok = token;
  has_unget_token = true;
}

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

// Jednoradkovy retezec "..."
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

// Viceradkovy retezec """..."""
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
  NUM_INT,
  NUM_DOT_START,
  NUM_FRAC,
  NUM_EXP_SIGN,
  NUM_EXP_FIRST,
  NUM_EXP
} NumState;

// Stavovy automat pro cteni celych a desetinnych cisel
// (Cast vytvorena za pomoci AI)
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
      state = NUM_DOT_START;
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

// Preskoci vnoreny blokovy komentar /* ... */
// (Cast vytvorena za pomoci AI)
static int skip_block_comment(bool *had_newline) {
  int depth = 1;
  *had_newline = false;

  while (depth > 0) {
    int c = read_char();
    if (c == EOF) {
      return ERR_LEX;
    }
    if (c == '\n') {
      *had_newline = true;
    } else if (c == '/') {
      int next = read_char();
      if (next == '*') {
        depth++;
      } else {
        unread_char(next);
      }
    } else if (c == '*') {
      int next = read_char();
      if (next == '/') {
        depth--;
      } else {
        unread_char(next);
      }
    }
  }
  return ERR_OK;
}

static int get_next_token_internal(Token *token) {
  if (token == NULL || src_file == NULL) {
    return ERR_INTERNAL;
  }

  while (true) {
    token->line = current_line;

    if (pending_dedents > 0) {
      pending_dedents--;
      token->type = TOKEN_DEDENT;
      return ERR_OK;
    }

    // Zpracovani odsazeni na zacatku radku a generovani INDENT/DEDENT
    // (Cast vytvorena za pomoci AI)
    if (at_line_start) {
      int spaces = 0;
      int c;

      while ((c = read_char()) == ' ') {
        spaces++;
      }

      if (c == '\t') {
        int after_tab = read_char();
        if (after_tab != '\n' && after_tab != '\r' && after_tab != EOF) {
          return ERR_LEX;
        }
        c = after_tab;
      }

      while (c == '/') {
        int next = read_char();
        if (next == '/') {
          while ((c = read_char()) != '\n' && c != EOF)
            ;
          break;
        } else if (next == '*') {
          bool had_nl = false;
          int err = skip_block_comment(&had_nl);
          if (err != ERR_OK) {
            return err;
          }
          if (had_nl) {
            saw_eol_since_last_token = true;
          }
          while ((c = read_char()) == ' ')
            ;
          if (c == '\t') {
            int after_tab = read_char();
            if (after_tab != '\n' && after_tab != '\r' && after_tab != EOF) {
              return ERR_LEX;
            }
            c = after_tab;
          }
        } else {
          unread_char(next);
          break;
        }
      }

      if (c == '\n') {
        saw_eol_since_last_token = true;
        continue;
      }
      if (c == '\r') {
        int next = read_char();
        if (next != '\n')
          unread_char(next);
        saw_eol_since_last_token = true;
        continue;
      }

      if (c == EOF) {
        if (!eof_dedents_done && indent_top > 0) {
          eof_dedents_done = true;
          pending_dedents = indent_top - 1;
          indent_top = 0;
          token->type = TOKEN_DEDENT;
          return ERR_OK;
        }
        token->type = TOKEN_EOF;
        return ERR_OK;
      }

      unread_char(c);
      at_line_start = false;

      if (paren_depth == 0) {
        int current_indent = indent_stack[indent_top];
        if (spaces > current_indent) {
          if (indent_top + 1 >= MAX_INDENT_DEPTH) {
            return ERR_INTERNAL;
          }
          indent_stack[++indent_top] = spaces;
          token->type = TOKEN_INDENT;
          return ERR_OK;
        } else if (spaces < current_indent) {
          while (indent_top > 0 && indent_stack[indent_top] > spaces) {
            indent_top--;
            pending_dedents++;
          }
          if (indent_stack[indent_top] != spaces) {
            return ERR_LEX;
          }
          pending_dedents--;
          token->type = TOKEN_DEDENT;
          return ERR_OK;
        }
      }
    }

    int c = read_char();
    token->line = current_line;

    if (c == ' ' || c == '\t' || c == '\r') {
      continue;
    }

    if (c == '\n') {
      at_line_start = true;
      saw_eol_since_last_token = true;
      if (paren_depth == 0) {
        token->type = TOKEN_EOL;
        return ERR_OK;
      }
      continue;
    }

    if (c == EOF) {
      at_line_start = true;
      if (paren_depth > 0) {
        return ERR_LEX;
      }
      token->type = TOKEN_EOL;
      return ERR_OK;
    }

    if (isalpha((unsigned char)c) || c == '_') {
      return scan_identifier(c, token);
    }

    if (isdigit((unsigned char)c)) {
      return scan_number(c, token);
    }

    if (c == '.') {
      int next = read_char();
      unread_char(next);
      if (next != EOF && isdigit((unsigned char)next)) {
        return scan_number('.', token);
      }
      token->type = TOKEN_DOT;
      return ERR_OK;
    }

    if (c == '"') {
      int c2 = read_char();
      if (c2 == '"') {
        int c3 = read_char();
        if (c3 == '"') {
          return read_multiline_string(token);
        }
        unread_char(c3);
        unread_char(c2);
        return read_string(token);
      }
      unread_char(c2);
      return read_string(token);
    }

    if (c == '@') {
      char m[5];
      for (int i = 0; i < 4; i++) {
        int ch = read_char();
        if (ch == EOF)
          return ERR_LEX;
        m[i] = (char)ch;
      }
      m[4] = '\0';
      int after = read_char();
      if (strcmp(m, "main") != 0 ||
          (after != EOF && (isalnum((unsigned char)after) || after == '_'))) {
        return ERR_LEX;
      }
      unread_char(after);
      token->type = TOKEN_AT_MAIN;
      return ERR_OK;
    }

    if (c == '/') {
      int next = read_char();
      if (next == '/') {
        while ((c = read_char()) != '\n' && c != EOF)
          ;
        unread_char(c);
        continue;
      } else if (next == '*') {
        bool had_nl = false;
        int err = skip_block_comment(&had_nl);
        if (err != ERR_OK)
          return err;

        if (had_nl) {
          saw_eol_since_last_token = true;
          while ((c = read_char()) == ' ' || c == '\t' || c == '\r')
            ;
          if (c == '/') {
            int n2 = read_char();
            if (n2 == '/') {
              while ((c = read_char()) != '\n' && c != EOF)
                ;
            } else {
              return ERR_LEX;
            }
          }
          if (c != '\n' && c != EOF) {
            return ERR_LEX;
          }
          unread_char(c);
        }
        continue;
      }
      unread_char(next);
      token->type = TOKEN_DIV;
      return ERR_OK;
    }

    switch (c) {
    case '+':
      token->type = TOKEN_PLUS;
      return ERR_OK;
    case '-':
      token->type = TOKEN_MINUS;
      return ERR_OK;
    case '*':
      token->type = TOKEN_MUL;
      return ERR_OK;
    case ':':
      token->type = TOKEN_COLON;
      return ERR_OK;
    case ',':
      token->type = TOKEN_COMMA;
      return ERR_OK;
    case ';':
      token->type = TOKEN_SEMICOLON;
      return ERR_OK;
    case '(':
      paren_depth++;
      token->type = TOKEN_LPAREN;
      return ERR_OK;
    case ')':
      if (paren_depth <= 0)
        return ERR_SYNTAX;
      paren_depth--;
      token->type = TOKEN_RPAREN;
      return ERR_OK;
    case '=': {
      int next = read_char();
      if (next == '=') {
        token->type = TOKEN_EQ;
      } else {
        unread_char(next);
        token->type = TOKEN_ASSIGN;
      }
      return ERR_OK;
    }
    case '!': {
      int next = read_char();
      if (next == '=') {
        token->type = TOKEN_NEQ;
        return ERR_OK;
      }
      return ERR_LEX;
    }
    case '<': {
      int next = read_char();
      if (next == '=') {
        token->type = TOKEN_LTE;
      } else {
        unread_char(next);
        token->type = TOKEN_LT;
      }
      return ERR_OK;
    }
    case '>': {
      int next = read_char();
      if (next == '=') {
        token->type = TOKEN_GTE;
      } else {
        unread_char(next);
        token->type = TOKEN_GT;
      }
      return ERR_OK;
    }
    default:
      return ERR_LEX;
    }
  }
}

int get_next_token(Token *token) {
  if (token == NULL) {
    return ERR_INTERNAL;
  }
  if (has_unget_token) {
    *token = unget_tok;
    has_unget_token = false;
    return ERR_OK;
  }
  bool had_eol = saw_eol_since_last_token;
  int err = get_next_token_internal(token);
  if (err == ERR_OK) {
    token->had_eol_before = had_eol || saw_eol_since_last_token;
    saw_eol_since_last_token = false;
  }
  return err;
}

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
  saw_eol_since_last_token = false;
  has_unget_token = false;
  return buf_init();
}

void scanner_free(void) {
  buf_free();
  src_file = NULL;
  has_unget_token = false;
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