/**
 * Autor: Martin Mika (xmikama00)
 *
 * [AI] Pri vytvareni tohoto souboru byla vyuzita AI (Claude - Opus 5.5) - debugging, komentare, ruzna konzultace k reseni problemu.
 */

#include "ir_gen.h"
#include "builtins.h"
#include "error.h"
#include <stdlib.h>

#define IR_GEN_MAX_ARGS 64

static bool is_relational(ExprNodeType t) {
  return t == EXPR_EQ || t == EXPR_NEQ || t == EXPR_LT || t == EXPR_LTE ||
         t == EXPR_GT || t == EXPR_GTE;
}

static bool is_numeric(DataType t) {
  return t == TYPE_INT || t == TYPE_DOUBLE;
}

// Prevede Int operand na Double (konstantu rovnou, jinak INT2FLOAT)
static IrOperand to_double(IrGen *g, IrOperand o) {
  if (o.kind == IR_OPD_INT) {
    return ir_double((double)o.val.i);
  }
  IrOperand t = ir_new_temp(g->prog);
  ir_emit(g->prog, IR_INT2FLOAT, t, o, ir_none());
  return t;
}

// Sjednoti typy dvou ciselnych operandu (implicitni konverze Int -> Double)
static DataType unify_numeric(IrGen *g, IrOperand *l, DataType lt,
                              IrOperand *r, DataType rt) {
  if (lt == TYPE_INT && rt == TYPE_DOUBLE) {
    *l = to_double(g, *l);
    return TYPE_DOUBLE;
  }
  if (lt == TYPE_DOUBLE && rt == TYPE_INT) {
    *r = to_double(g, *r);
    return TYPE_DOUBLE;
  }
  return lt;
}

// [AI] Upraveno AI nastrojem Claude
int ir_gen_convert(IrGen *g, IrOperand *op, DataType *type, DataType want) {
  if (want == TYPE_UNKNOWN || *type == TYPE_UNKNOWN || *type == want) {
    return ERR_OK;
  }
  if (want == TYPE_DOUBLE && *type == TYPE_INT) {
    *op = to_double(g, *op);
    *type = TYPE_DOUBLE;
    return g->prog->error;
  }
  return ERR_SEM_TYPE;
}

static int gen_call(IrGen *g, const ExprNode *e, IrOperand *out,
                    DataType *out_type) {
  if (e->arg_count > IR_GEN_MAX_ARGS) {
    return ERR_INTERNAL;
  }
  const BuiltinInfo *info = builtin_find(e->value.str_val);
  IrSym sym = {ir_none(), TYPE_UNKNOWN, NULL, 0};
  if (info == NULL) {
    int err = g->resolve(g->ctx, e, &sym);
    if (err != ERR_OK) {
      return err;
    }
    if (sym.params != NULL && sym.param_count != e->arg_count) {
      return ERR_SEM_PARAM;
    }
  }

  IrOperand args[IR_GEN_MAX_ARGS];
  DataType types[IR_GEN_MAX_ARGS];
  for (size_t i = 0; i < e->arg_count; i++) {
    int err = ir_gen_expr(g, e->args[i], &args[i], &types[i]);
    if (err == ERR_OK && sym.params != NULL) {
      err = ir_gen_convert(g, &args[i], &types[i], sym.params[i]);
      if (err == ERR_SEM_TYPE) {
        err = ERR_SEM_PARAM;
      }
    }
    if (err != ERR_OK) {
      return err;
    }
  }
  if (info != NULL &&
      builtin_check_args(info, types, e->arg_count) != ERR_OK) {
    return ERR_SEM_PARAM;
  }
  for (size_t i = 0; i < e->arg_count; i++) {
    ir_emit(g->prog, IR_PARAM, ir_none(), args[i], ir_int(types[i]));
  }

  IrOperand res = ir_new_temp(g->prog);
  IrOperand argc = ir_int((int64_t)e->arg_count);
  if (info != NULL) {
    ir_emit(g->prog, IR_CALL_BUILTIN, res, ir_int(info->id), argc);
    *out_type = info->ret_type;
  } else {
    ir_emit(g->prog, IR_CALL, res, ir_func(e->value.str_val), argc);
    *out_type = sym.type;
  }
  *out = res;
  return g->prog->error;
}

// Prelozi relaci na bool hodnotu; kazda docasna promenna se prirazuje
// jen jednou (na tom stavi propagace konstant v optimalizatoru)
static int gen_relation(IrGen *g, ExprNodeType op, IrOperand l, IrOperand r,
                        IrOperand *out) {
  IrOp base;
  bool negate = false;
  switch (op) {
  case EXPR_LT:
    base = IR_LT;
    break;
  case EXPR_GT:
    base = IR_GT;
    break;
  case EXPR_EQ:
    base = IR_EQ;
    break;
  case EXPR_LTE: // a <= b  ==  !(a > b)
    base = IR_GT;
    negate = true;
    break;
  case EXPR_GTE: // a >= b  ==  !(a < b)
    base = IR_LT;
    negate = true;
    break;
  case EXPR_NEQ:
    base = IR_EQ;
    negate = true;
    break;
  default:
    return ERR_INTERNAL;
  }
  IrOperand t = ir_new_temp(g->prog);
  ir_emit(g->prog, base, t, l, r);
  if (negate) {
    IrOperand n = ir_new_temp(g->prog);
    ir_emit(g->prog, IR_NOT, n, t, ir_none());
    t = n;
  }
  *out = t;
  return g->prog->error;
}

// Vyhodnoti oba operandy binarniho uzlu a sjednoti jejich typy
static int gen_operands(IrGen *g, const ExprNode *e, IrOperand *l,
                        IrOperand *r, DataType *type) {
  DataType lt, rt;
  int err = ir_gen_expr(g, e->left, l, &lt);
  if (err == ERR_OK) {
    err = ir_gen_expr(g, e->right, r, &rt);
  }
  if (err != ERR_OK) {
    return err;
  }
  // Neznamy typ (napr. dopredne volani funkce bez uvedeneho navratoveho
  // typu): prevezme typ druheho operandu, kontrolu udelala semantika
  if (lt == TYPE_UNKNOWN) {
    lt = rt;
  } else if (rt == TYPE_UNKNOWN) {
    rt = lt;
  }
  if (is_numeric(lt) && is_numeric(rt)) {
    *type = unify_numeric(g, l, lt, r, rt);
  } else if (lt == rt) {
    *type = lt;
  } else {
    return ERR_SEM_TYPE;
  }
  return g->prog->error;
}

int ir_gen_expr(IrGen *g, const ExprNode *e, IrOperand *out,
                DataType *out_type) {
  if (e == NULL) {
    return ERR_INTERNAL;
  }
  switch (e->type) {
  case EXPR_INT:
    *out = ir_int(e->value.int_val);
    *out_type = TYPE_INT;
    return ERR_OK;
  case EXPR_DOUBLE:
    *out = ir_double(e->value.double_val);
    *out_type = TYPE_DOUBLE;
    return ERR_OK;
  case EXPR_STRING:
    *out = ir_string(e->value.str_val);
    *out_type = TYPE_STRING;
    return ERR_OK;
  case EXPR_UNIT:
    *out = ir_nil();
    *out_type = TYPE_UNIT;
    return ERR_OK;
  case EXPR_ID: {
    IrSym sym;
    int err = g->resolve(g->ctx, e, &sym);
    if (err == ERR_OK) {
      *out = sym.op;
      *out_type = sym.type;
    }
    return err;
  }
  case EXPR_CALL:
    return gen_call(g, e, out, out_type);
  default:
    break;
  }

  IrOperand l, r;
  DataType type;
  int err = gen_operands(g, e, &l, &r, &type);
  if (err != ERR_OK) {
    return err;
  }

  if (is_relational(e->type)) {
    // Usporadani jen nad cisly a retezci, == a != nad libovolnym typem
    if (e->type != EXPR_EQ && e->type != EXPR_NEQ && !is_numeric(type) &&
        type != TYPE_STRING && type != TYPE_UNKNOWN) {
      return ERR_SEM_TYPE;
    }
    *out_type = TYPE_BOOL; // v IFJ26 bez rozsireni jen v podmince
    return gen_relation(g, e->type, l, r, out);
  }

  IrOp op;
  switch (e->type) {
  case EXPR_ADD:
    op = type == TYPE_STRING ? IR_CONCAT : IR_ADD;
    break;
  case EXPR_SUB:
    op = IR_SUB;
    break;
  case EXPR_MUL:
    op = IR_MUL;
    break;
  case EXPR_DIV:
    op = type == TYPE_INT ? IR_IDIV : IR_DIV;
    break;
  default:
    return ERR_INTERNAL;
  }
  if (op != IR_CONCAT && !is_numeric(type) && type != TYPE_UNKNOWN) {
    return ERR_SEM_TYPE;
  }

  IrOperand t = ir_new_temp(g->prog);
  ir_emit(g->prog, op, t, l, r);
  *out = t;
  *out_type = type;
  return g->prog->error;
}

int ir_gen_cond(IrGen *g, const ExprNode *e, IrOperand false_label) {
  if (e == NULL || !is_relational(e->type)) {
    return ERR_SEM_TYPE; // Podminka musi byt relace
  }
  IrOperand l, r;
  DataType type;
  int err = gen_operands(g, e, &l, &r, &type);
  if (err != ERR_OK) {
    return err;
  }
  // == a != se prelozi primo na podmineny skok bez docasne promenne
  if (e->type == EXPR_EQ) {
    ir_emit(g->prog, IR_JUMPIFNEQ, false_label, l, r);
    return g->prog->error;
  }
  if (e->type == EXPR_NEQ) {
    ir_emit(g->prog, IR_JUMPIFEQ, false_label, l, r);
    return g->prog->error;
  }
  if (!is_numeric(type) && type != TYPE_STRING && type != TYPE_UNKNOWN) {
    return ERR_SEM_TYPE;
  }
  // Bez NOT: a <= b je nepravda prave kdyz a > b (obdobne >=)
  IrOp op = IR_LT;
  bool jump_if = false;
  switch (e->type) {
  case EXPR_LT:
    break;
  case EXPR_GT:
    op = IR_GT;
    break;
  case EXPR_LTE:
    op = IR_GT;
    jump_if = true;
    break;
  default: // EXPR_GTE
    jump_if = true;
    break;
  }
  IrOperand t = ir_new_temp(g->prog);
  ir_emit(g->prog, op, t, l, r);
  ir_emit(g->prog, IR_JUMPIFEQ, false_label, t, ir_bool(jump_if));
  return g->prog->error;
}
