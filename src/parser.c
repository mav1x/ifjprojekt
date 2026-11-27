/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Lucas Neuman (xneumal00)
 */

#include "parser.h"
#include "error.h"
#include "psa.h"
#include "scanner.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  Token curr;
} ParserState;

static int parser_advance(ParserState *ps) {
  return get_next_token(&ps->curr);
}

static int skip_eols(ParserState *ps) {
  while (ps->curr.type == TOKEN_EOL) {
    int err = parser_advance(ps);
    if (err != ERR_OK) {
      return err;
    }
  }
  return ERR_OK;
}

static int expect_token(ParserState *ps, TokenType expected) {
  if (ps->curr.type != expected) {
    return ERR_SYNTAX;
  }
  token_free(&ps->curr);
  return parser_advance(ps);
}

// Konec prikazu: konec radku, nebo strednik pred dalsim prikazem na radku
static int expect_stmt_end(ParserState *ps) {
  if (ps->curr.type == TOKEN_SEMICOLON) {
    return expect_token(ps, TOKEN_SEMICOLON);
  }
  return expect_token(ps, TOKEN_EOL);
}

static bool is_type_token(TokenType t) {
  return t == TOKEN_KW_INT || t == TOKEN_KW_DOUBLE || t == TOKEN_KW_STRING ||
         t == TOKEN_KW_UNIT;
}

static DataType token_to_datatype(TokenType t) {
  switch (t) {
  case TOKEN_KW_INT:
    return TYPE_INT;
  case TOKEN_KW_DOUBLE:
    return TYPE_DOUBLE;
  case TOKEN_KW_STRING:
    return TYPE_STRING;
  case TOKEN_KW_UNIT:
    return TYPE_UNIT;
  default:
    return TYPE_UNKNOWN;
  }
}

static int parse_type(ParserState *ps, DataType *out_type) {
  if (!is_type_token(ps->curr.type)) {
    return ERR_SYNTAX;
  }
  *out_type = token_to_datatype(ps->curr.type);
  return parser_advance(ps);
}

static int block_append(Block *block, Stmt *stmt) {
  Stmt **tmp =
      (Stmt **)realloc(block->items, (block->count + 1) * sizeof(Stmt *));
  if (tmp == NULL) {
    return ERR_INTERNAL;
  }
  block->items = tmp;
  block->items[block->count++] = stmt;
  return ERR_OK;
}

static int program_append(Program *prog, FuncDef *func) {
  FuncDef **tmp =
      (FuncDef **)realloc(prog->funcs, (prog->count + 1) * sizeof(FuncDef *));
  if (tmp == NULL) {
    return ERR_INTERNAL;
  }
  prog->funcs = tmp;
  prog->funcs[prog->count++] = func;
  return ERR_OK;
}

static int parse_stmt(ParserState *ps, Stmt **out_stmt);

// Odsazeny blok: EOL INDENT ... DEDENT
static int parse_block(ParserState *ps, Block *out_block) {
  out_block->items = NULL;
  out_block->count = 0;

  if (ps->curr.type != TOKEN_EOL) {
    return ERR_SYNTAX;
  }
  int err = skip_eols(ps);
  if (err != ERR_OK) {
    return err;
  }

  err = expect_token(ps, TOKEN_INDENT);
  if (err != ERR_OK) {
    return err;
  }

  while (true) {
    err = skip_eols(ps);
    if (err != ERR_OK) {
      block_free(out_block);
      return err;
    }
    if (ps->curr.type == TOKEN_DEDENT) {
      err = parser_advance(ps);
      if (err != ERR_OK) {
        block_free(out_block);
        return err;
      }
      break;
    }
    if (ps->curr.type == TOKEN_EOF) {
      block_free(out_block);
      return ERR_SYNTAX;
    }

    Stmt *stmt = NULL;
    err = parse_stmt(ps, &stmt);
    if (err != ERR_OK) {
      block_free(out_block);
      return err;
    }
    err = block_append(out_block, stmt);
    if (err != ERR_OK) {
      stmt_free(stmt);
      block_free(out_block);
      return err;
    }
  }

  return ERR_OK;
}

static int parse_stmt(ParserState *ps, Stmt **out_stmt) {
  *out_stmt = NULL;
  int line = ps->curr.line;
  int err = ERR_OK;

  // val / var name [: Type] = expr EOL
  if (ps->curr.type == TOKEN_KW_VAL || ps->curr.type == TOKEN_KW_VAR) {
    bool is_mut = (ps->curr.type == TOKEN_KW_VAR);
    err = parser_advance(ps);
    if (err != ERR_OK) {
      return err;
    }

    if (ps->curr.type != TOKEN_ID) {
      return ERR_SYNTAX;
    }
    char *var_name = ps->curr.value.str_val;
    ps->curr.value.str_val = NULL;

    err = parser_advance(ps);
    if (err != ERR_OK) {
      free(var_name);
      return err;
    }

    DataType decl_type = TYPE_UNKNOWN;
    if (ps->curr.type == TOKEN_COLON) {
      err = parser_advance(ps);
      if (err != ERR_OK) {
        free(var_name);
        return err;
      }
      err = parse_type(ps, &decl_type);
      if (err != ERR_OK) {
        free(var_name);
        return err;
      }
    }

    err = expect_token(ps, TOKEN_ASSIGN);
    if (err != ERR_OK) {
      free(var_name);
      return err;
    }

    ExprNode *init_expr = NULL;
    err = psa_parse_expr(&ps->curr, &init_expr);
    if (err != ERR_OK) {
      free(var_name);
      return err;
    }

    err = expect_stmt_end(ps);
    if (err != ERR_OK) {
      free(var_name);
      expr_tree_free(init_expr);
      return err;
    }

    Stmt *stmt = (Stmt *)calloc(1, sizeof(Stmt));
    if (stmt == NULL) {
      free(var_name);
      expr_tree_free(init_expr);
      return ERR_INTERNAL;
    }
    stmt->type = STMT_VAR;
    stmt->line = line;
    stmt->name = var_name;
    stmt->is_mutable = is_mut;
    stmt->decl_type = decl_type;
    stmt->expr = init_expr;
    *out_stmt = stmt;
    return ERR_OK;
  }

  // if expr then block else block
  if (ps->curr.type == TOKEN_KW_IF) {
    err = parser_advance(ps);
    if (err != ERR_OK) {
      return err;
    }

    ExprNode *cond = NULL;
    err = psa_parse_expr(&ps->curr, &cond);
    if (err != ERR_OK) {
      return err;
    }

    err = expect_token(ps, TOKEN_KW_THEN);
    if (err != ERR_OK) {
      expr_tree_free(cond);
      return err;
    }

    Block then_blk = {NULL, 0};
    err = parse_block(ps, &then_blk);
    if (err != ERR_OK) {
      expr_tree_free(cond);
      return err;
    }

    err = skip_eols(ps);
    if (err != ERR_OK) {
      expr_tree_free(cond);
      block_free(&then_blk);
      return err;
    }

    err = expect_token(ps, TOKEN_KW_ELSE);
    if (err != ERR_OK) {
      expr_tree_free(cond);
      block_free(&then_blk);
      return err;
    }

    Block else_blk = {NULL, 0};
    err = parse_block(ps, &else_blk);
    if (err != ERR_OK) {
      expr_tree_free(cond);
      block_free(&then_blk);
      return err;
    }

    Stmt *stmt = (Stmt *)calloc(1, sizeof(Stmt));
    if (stmt == NULL) {
      expr_tree_free(cond);
      block_free(&then_blk);
      block_free(&else_blk);
      return ERR_INTERNAL;
    }
    stmt->type = STMT_IF;
    stmt->line = line;
    stmt->expr = cond;
    stmt->then_block = then_blk;
    stmt->else_block = else_blk;
    *out_stmt = stmt;
    return ERR_OK;
  }

  // while expr do block
  if (ps->curr.type == TOKEN_KW_WHILE) {
    err = parser_advance(ps);
    if (err != ERR_OK) {
      return err;
    }

    ExprNode *cond = NULL;
    err = psa_parse_expr(&ps->curr, &cond);
    if (err != ERR_OK) {
      return err;
    }

    err = expect_token(ps, TOKEN_KW_DO);
    if (err != ERR_OK) {
      expr_tree_free(cond);
      return err;
    }

    Block body_blk = {NULL, 0};
    err = parse_block(ps, &body_blk);
    if (err != ERR_OK) {
      expr_tree_free(cond);
      return err;
    }

    Stmt *stmt = (Stmt *)calloc(1, sizeof(Stmt));
    if (stmt == NULL) {
      expr_tree_free(cond);
      block_free(&body_blk);
      return ERR_INTERNAL;
    }
    stmt->type = STMT_WHILE;
    stmt->line = line;
    stmt->expr = cond;
    stmt->then_block = body_blk;
    *out_stmt = stmt;
    return ERR_OK;
  }

  // return [expr] EOL
  if (ps->curr.type == TOKEN_KW_RETURN) {
    err = parser_advance(ps);
    if (err != ERR_OK) {
      return err;
    }

    ExprNode *ret_expr = NULL;
    if (ps->curr.type != TOKEN_EOL && ps->curr.type != TOKEN_SEMICOLON) {
      err = psa_parse_expr(&ps->curr, &ret_expr);
      if (err != ERR_OK) {
        return err;
      }
    }

    err = expect_stmt_end(ps);
    if (err != ERR_OK) {
      expr_tree_free(ret_expr);
      return err;
    }

    Stmt *stmt = (Stmt *)calloc(1, sizeof(Stmt));
    if (stmt == NULL) {
      expr_tree_free(ret_expr);
      return ERR_INTERNAL;
    }
    stmt->type = STMT_RETURN;
    stmt->line = line;
    stmt->expr = ret_expr;
    *out_stmt = stmt;
    return ERR_OK;
  }

  // Rozliseni prirazeni (ID = expr) vs. vyraz / volani funkce (ID(...))
  // Pri tvorbe vyuzito AI
  if (ps->curr.type == TOKEN_ID) {
    Token next_tok;
    err = get_next_token(&next_tok);
    if (err != ERR_OK) {
      return err;
    }

    if (next_tok.type == TOKEN_ASSIGN) {
      char *lhs_name = ps->curr.value.str_val;
      ps->curr.value.str_val = NULL;
      token_free(&next_tok);

      err = parser_advance(ps);
      if (err != ERR_OK) {
        free(lhs_name);
        return err;
      }

      ExprNode *rhs = NULL;
      err = psa_parse_expr(&ps->curr, &rhs);
      if (err != ERR_OK) {
        free(lhs_name);
        return err;
      }

      err = expect_stmt_end(ps);
      if (err != ERR_OK) {
        free(lhs_name);
        expr_tree_free(rhs);
        return err;
      }

      Stmt *stmt = (Stmt *)calloc(1, sizeof(Stmt));
      if (stmt == NULL) {
        free(lhs_name);
        expr_tree_free(rhs);
        return ERR_INTERNAL;
      }
      stmt->type = STMT_ASSIGN;
      stmt->line = line;
      stmt->name = lhs_name;
      stmt->expr = rhs;
      *out_stmt = stmt;
      return ERR_OK;
    }

    scanner_unget_token(next_tok);
  }

  // Samostatny vyraz nebo volani funkce
  ExprNode *expr = NULL;
  err = psa_parse_expr(&ps->curr, &expr);
  if (err != ERR_OK) {
    return err;
  }

  err = expect_stmt_end(ps);
  if (err != ERR_OK) {
    expr_tree_free(expr);
    return err;
  }

  Stmt *stmt = (Stmt *)calloc(1, sizeof(Stmt));
  if (stmt == NULL) {
    expr_tree_free(expr);
    return ERR_INTERNAL;
  }
  stmt->type = STMT_EXPR;
  stmt->line = line;
  stmt->expr = expr;
  *out_stmt = stmt;
  return ERR_OK;
}

static int parse_param_list(ParserState *ps, FuncDef *func) {
  func->param_names = NULL;
  func->param_types = NULL;
  func->param_count = 0;

  if (ps->curr.type == TOKEN_RPAREN) {
    return parser_advance(ps);
  }

  while (true) {
    if (ps->curr.type != TOKEN_ID) {
      return ERR_SYNTAX;
    }
    char *pname = ps->curr.value.str_val;
    ps->curr.value.str_val = NULL;

    int err = parser_advance(ps);
    if (err != ERR_OK) {
      free(pname);
      return err;
    }

    err = expect_token(ps, TOKEN_COLON);
    if (err != ERR_OK) {
      free(pname);
      return err;
    }

    DataType ptype = TYPE_UNKNOWN;
    err = parse_type(ps, &ptype);
    if (err != ERR_OK) {
      free(pname);
      return err;
    }

    char **new_names = (char **)realloc(
        func->param_names, (func->param_count + 1) * sizeof(char *));
    DataType *new_types = (DataType *)realloc(
        func->param_types, (func->param_count + 1) * sizeof(DataType));
    if (new_names == NULL || new_types == NULL) {
      free(pname);
      free(new_names);
      free(new_types);
      return ERR_INTERNAL;
    }
    func->param_names = new_names;
    func->param_types = new_types;
    func->param_names[func->param_count] = pname;
    func->param_types[func->param_count] = ptype;
    func->param_count++;

    // Pri tvorbe vyuzito AI
    if (ps->curr.type == TOKEN_COMMA) {
      err = parser_advance(ps);
      if (err != ERR_OK) {
        return err;
      }
      if (ps->curr.type == TOKEN_RPAREN) {
        if (!ps->curr.had_eol_before) {
          return ERR_SYNTAX;
        }
        return parser_advance(ps);
      }
      continue;
    }

    if (ps->curr.type == TOKEN_RPAREN) {
      return parser_advance(ps);
    }

    return ERR_SYNTAX;
  }
}

// Definice funkce: [@main [EOL]] def ID ( params ) [: Type] = body
static int parse_func_def(ParserState *ps, FuncDef **out_func) {
  *out_func = NULL;
  bool is_main = false;

  if (ps->curr.type == TOKEN_AT_MAIN) {
    is_main = true;
    int err = parser_advance(ps);
    if (err != ERR_OK) {
      return err;
    }
    // Anotace muze byt na samostatnem radku i na radku s def
    err = skip_eols(ps);
    if (err != ERR_OK) {
      return err;
    }
  }

  int err = expect_token(ps, TOKEN_KW_DEF);
  if (err != ERR_OK) {
    return err;
  }

  if (ps->curr.type != TOKEN_ID) {
    return ERR_SYNTAX;
  }
  char *func_name = ps->curr.value.str_val;
  ps->curr.value.str_val = NULL;

  err = parser_advance(ps);
  if (err != ERR_OK) {
    free(func_name);
    return err;
  }

  FuncDef *func = (FuncDef *)calloc(1, sizeof(FuncDef));
  if (func == NULL) {
    free(func_name);
    return ERR_INTERNAL;
  }
  func->name = func_name;
  func->is_main = is_main;
  func->ret_type = TYPE_UNKNOWN;

  err = expect_token(ps, TOKEN_LPAREN);
  if (err != ERR_OK) {
    func_free(func);
    return err;
  }

  err = parse_param_list(ps, func);
  if (err != ERR_OK) {
    func_free(func);
    return err;
  }

  if (ps->curr.type == TOKEN_COLON) {
    err = parser_advance(ps);
    if (err != ERR_OK) {
      func_free(func);
      return err;
    }
    err = parse_type(ps, &func->ret_type);
    if (err != ERR_OK) {
      func_free(func);
      return err;
    }
  }

  err = expect_token(ps, TOKEN_ASSIGN);
  if (err != ERR_OK) {
    func_free(func);
    return err;
  }

  if (ps->curr.type == TOKEN_EOL) {
    err = parse_block(ps, &func->body);
    if (err != ERR_OK) {
      func_free(func);
      return err;
    }
  } else {
    int body_line = ps->curr.line;
    ExprNode *body_expr = NULL;
    err = psa_parse_expr(&ps->curr, &body_expr);
    if (err != ERR_OK) {
      func_free(func);
      return err;
    }

    err = expect_token(ps, TOKEN_EOL);
    if (err != ERR_OK) {
      expr_tree_free(body_expr);
      func_free(func);
      return err;
    }

    Stmt *single_stmt = (Stmt *)calloc(1, sizeof(Stmt));
    if (single_stmt == NULL) {
      expr_tree_free(body_expr);
      func_free(func);
      return ERR_INTERNAL;
    }
    single_stmt->type = STMT_EXPR;
    single_stmt->line = body_line;
    single_stmt->expr = body_expr;

    err = block_append(&func->body, single_stmt);
    if (err != ERR_OK) {
      stmt_free(single_stmt);
      func_free(func);
      return err;
    }
  }

  *out_func = func;
  return ERR_OK;
}

// Povinny prolog: import ifj26.* EOL
static int parse_prolog(ParserState *ps) {
  int err = skip_eols(ps);
  if (err != ERR_OK) {
    return err;
  }

  err = expect_token(ps, TOKEN_KW_IMPORT);
  if (err != ERR_OK) {
    return err;
  }

  if (ps->curr.type != TOKEN_ID || ps->curr.value.str_val == NULL ||
      strcmp(ps->curr.value.str_val, "ifj26") != 0) {
    return ERR_SYNTAX;
  }
  err = expect_token(ps, TOKEN_ID);
  if (err == ERR_OK) {
    err = expect_token(ps, TOKEN_DOT);
  }
  if (err == ERR_OK) {
    err = expect_token(ps, TOKEN_MUL);
  }
  if (err != ERR_OK) {
    return err;
  }

  return expect_token(ps, TOKEN_EOL);
}

int parse_program(Program **out_prog) {
  *out_prog = NULL;

  ParserState ps;
  memset(&ps, 0, sizeof(ParserState));

  int err = parser_advance(&ps);
  if (err != ERR_OK) {
    return err;
  }

  err = parse_prolog(&ps);
  if (err != ERR_OK) {
    token_free(&ps.curr);
    return err;
  }

  Program *prog = (Program *)calloc(1, sizeof(Program));
  if (prog == NULL) {
    token_free(&ps.curr);
    return ERR_INTERNAL;
  }

  while (true) {
    err = skip_eols(&ps);
    if (err != ERR_OK) {
      token_free(&ps.curr);
      program_free(prog);
      free(prog);
      return err;
    }

    if (ps.curr.type == TOKEN_EOF) {
      break;
    }

    if (ps.curr.type != TOKEN_AT_MAIN && ps.curr.type != TOKEN_KW_DEF) {
      token_free(&ps.curr);
      program_free(prog);
      free(prog);
      return ERR_SYNTAX;
    }

    FuncDef *func = NULL;
    err = parse_func_def(&ps, &func);
    if (err != ERR_OK) {
      token_free(&ps.curr);
      program_free(prog);
      free(prog);
      return err;
    }

    err = program_append(prog, func);
    if (err != ERR_OK) {
      func_free(func);
      token_free(&ps.curr);
      program_free(prog);
      free(prog);
      return err;
    }
  }

  token_free(&ps.curr);
  *out_prog = prog;
  return ERR_OK;
}