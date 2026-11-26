/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#include "emit.h"
#include "error.h"
#include <inttypes.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define EMIT_INITIAL_CAP 4096
#define STR_INITIAL_CAP 32

// Dynamicky retezec
typedef struct {
  char *data; // Obsah ukonceny '\0'
  size_t len; // Delka bez '\0'
  size_t cap; // Alokovana kapacita v bytech
} StrBuf;

static int sb_init(StrBuf *sb, size_t cap) {
  sb->data = (char *)malloc(cap);
  if (sb->data == NULL) {
    sb->len = sb->cap = 0;
    return ERR_INTERNAL;
  }
  sb->data[0] = '\0';
  sb->len = 0;
  sb->cap = cap;
  return ERR_OK;
}

// Zajisti misto pro dalsich extra znaku (plus '\0')
static int sb_reserve(StrBuf *sb, size_t extra) {
  if (sb->len + extra + 1 <= sb->cap) {
    return ERR_OK;
  }
  size_t new_cap = sb->cap ? sb->cap : STR_INITIAL_CAP;
  while (sb->len + extra + 1 > new_cap) {
    new_cap *= 2;
  }
  char *tmp = (char *)realloc(sb->data, new_cap);
  if (tmp == NULL) {
    return ERR_INTERNAL;
  }
  sb->data = tmp;
  sb->cap = new_cap;
  return ERR_OK;
}

// Pripoji formatovany text (obdoba vsprintf)
static int sb_vappendf(StrBuf *sb, const char *fmt, va_list ap) {
  va_list ap_copy;
  va_copy(ap_copy, ap);
  int needed = vsnprintf(NULL, 0, fmt, ap_copy);
  va_end(ap_copy);
  if (needed < 0) {
    return ERR_INTERNAL;
  }
  if (sb_reserve(sb, (size_t)needed) != ERR_OK) {
    return ERR_INTERNAL;
  }
  vsnprintf(sb->data + sb->len, (size_t)needed + 1, fmt, ap);
  sb->len += (size_t)needed;
  return ERR_OK;
}

static int sb_appendf(StrBuf *sb, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int err = sb_vappendf(sb, fmt, ap);
  va_end(ap);
  return err;
}

static int sb_append_char(StrBuf *sb, char c) {
  if (sb_reserve(sb, 1) != ERR_OK) {
    return ERR_INTERNAL;
  }
  sb->data[sb->len++] = c;
  sb->data[sb->len] = '\0';
  return ERR_OK;
}

static void sb_free(StrBuf *sb) {
  free(sb->data);
  sb->data = NULL;
  sb->len = sb->cap = 0;
}

// Stav vystupu
static StrBuf sections[EMIT_SEC_COUNT];
static EmitSection current_section = EMIT_SEC_MAIN;
static int emit_error = ERR_OK; // Prvni chyba zustava nastavena
static bool emit_ready = false;
static unsigned long label_counter = 0;

int emit_init(void) {
  emit_free();
  for (int i = 0; i < EMIT_SEC_COUNT; i++) {
    if (sb_init(&sections[i], EMIT_INITIAL_CAP) != ERR_OK) {
      emit_free();
      emit_error = ERR_INTERNAL;
      return ERR_INTERNAL;
    }
  }
  current_section = EMIT_SEC_MAIN;
  emit_error = ERR_OK;
  emit_ready = true;
  return ERR_OK;
}

void emit_free(void) {
  for (int i = 0; i < EMIT_SEC_COUNT; i++) {
    sb_free(&sections[i]);
  }
  current_section = EMIT_SEC_MAIN;
  emit_error = ERR_OK;
  emit_ready = false;
  label_counter = 0;
}

void emit_set_section(EmitSection sec) {
  if (sec >= 0 && sec < EMIT_SEC_COUNT) {
    current_section = sec;
  }
}

EmitSection emit_get_section(void) { return current_section; }

int emit(const char *fmt, ...) {
  if (!emit_ready || emit_error != ERR_OK) {
    emit_error = ERR_INTERNAL;
    return ERR_INTERNAL;
  }
  StrBuf *sb = &sections[current_section];
  va_list ap;
  va_start(ap, fmt);
  int err = sb_vappendf(sb, fmt, ap);
  va_end(ap);
  if (err == ERR_OK) {
    err = sb_append_char(sb, '\n');
  }
  if (err != ERR_OK) {
    emit_error = ERR_INTERNAL;
  }
  return err;
}

int emit_status(void) { return emit_ready ? emit_error : ERR_INTERNAL; }

int emit_flush(FILE *out) {
  if (emit_status() != ERR_OK) {
    return ERR_INTERNAL;
  }
  if (fputs(".IFJcode26\n", out) == EOF) {
    return ERR_INTERNAL;
  }
  for (int i = 0; i < EMIT_SEC_COUNT; i++) {
    if (sections[i].len > 0 &&
        fwrite(sections[i].data, 1, sections[i].len, out) != sections[i].len) {
      return ERR_INTERNAL;
    }
  }
  return fflush(out) == 0 ? ERR_OK : ERR_INTERNAL;
}

// Vytvori novy retezec podle formatu (obdoba asprintf)
static char *str_format(const char *fmt, ...) {
  StrBuf sb;
  if (sb_init(&sb, STR_INITIAL_CAP) != ERR_OK) {
    return NULL;
  }
  va_list ap;
  va_start(ap, fmt);
  int err = sb_vappendf(&sb, fmt, ap);
  va_end(ap);
  if (err != ERR_OK) {
    sb_free(&sb);
    return NULL;
  }
  return sb.data;
}

char *op_int(int64_t value) { return str_format("int@%" PRId64, value); }

char *op_float(double value) { return str_format("float@%a", value); }

char *op_bool(bool value) {
  return str_format("bool@%s", value ? "true" : "false");
}

char *op_nil(void) { return str_format("nil@nil"); }

char *op_string(const char *value) {
  StrBuf sb;
  if (sb_init(&sb, STR_INITIAL_CAP) != ERR_OK) {
    return NULL;
  }
  int err = sb_appendf(&sb, "string@");
  for (const unsigned char *p = (const unsigned char *)value;
       err == ERR_OK && *p != '\0'; p++) {
    // Escapuje 000-032, # a \ (dle specifikace) a znaky od 127 vyse
    if (*p <= 32 || *p == '#' || *p == '\\' || *p >= 127) {
      err = sb_appendf(&sb, "\\%03u", (unsigned)*p);
    } else {
      err = sb_append_char(&sb, (char)*p);
    }
  }
  if (err != ERR_OK) {
    sb_free(&sb);
    return NULL;
  }
  return sb.data;
}

char *op_var(const char *frame, const char *name) {
  return str_format("%s@%s", frame, name);
}

// Prefix $$ nemuze kolidovat s identifikatory jazyka IFJ26
char *label_new(const char *hint) {
  return str_format("$$%s_%lu", hint, label_counter++);
}
