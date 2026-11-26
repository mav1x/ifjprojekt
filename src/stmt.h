/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef STMT_H
#define STMT_H

#include "datatype.h"
#include "psa.h"
#include <stdbool.h>
#include <stddef.h>

// Prikazy jazyka IFJ26 (vystup hlavniho parseru)
typedef enum {
  STMT_VAR,    // val/var name [: decl_type] = expr
  STMT_ASSIGN, // name = expr
  STMT_EXPR,   // Samostatny vyraz nebo volani
  STMT_IF,     // if expr then then_block else else_block
  STMT_WHILE,  // while expr do then_block
  STMT_RETURN  // return [expr]
} StmtType;

typedef struct Stmt Stmt;

// Sekvence prikazu bloku
typedef struct {
  Stmt **items;
  size_t count;
} Block;

struct Stmt {
  StmtType type;
  int line;
  char *name;         // STMT_VAR, STMT_ASSIGN
  bool is_mutable;    // STMT_VAR: true pro var
  DataType decl_type; // STMT_VAR: TYPE_UNKNOWN = typ neuveden
  ExprNode *expr;     // Inicializace, prava strana, podminka nebo hodnota
                      // return (NULL = samostatny return)
  Block then_block;   // STMT_IF, telo STMT_WHILE
  Block else_block;   // STMT_IF
};

// Definice funkce
typedef struct {
  char *name;
  bool is_main;         // Funkce s anotaci @main
  char **param_names;
  DataType *param_types;
  size_t param_count;
  DataType ret_type;    // Neuvedeny typ doplni semantika (odvozeny typ)
  Block body;           // Jednoradkove telo je blok s jednim prikazem
} FuncDef;

// Cely program: definice funkci v poradi ze zdrojoveho kodu
typedef struct {
  FuncDef **funcs;
  size_t count;
} Program;

// Uvolni prikaz vcetne vyrazu a vnorenych bloku
void stmt_free(Stmt *stmt);

// Uvolni vsechny prikazy bloku a pole items
void block_free(Block *block);

void func_free(FuncDef *func);

// Uvolni vsechny funkce programu a pole funcs
void program_free(Program *prog);

#endif // STMT_H
