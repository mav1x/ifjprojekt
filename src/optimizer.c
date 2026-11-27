/**
 * Autor: Martin Mika (xmikama00)
 *
 * [AI] Pri vytvareni tohoto souboru byla vyuzita AI (Claude - Opus 5.5) - debugging, komentare, ruzna konzultace k reseni problemu.
 */

#include "optimizer.h"
#include "error.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define OPT_MAX_ROUNDS 16

// Statistika docasnych promennych (indexovano id)
typedef struct {
  int defs;     // Pocet prirazeni
  int uses;     // Pocet pouziti jako operand
  size_t def_i; // Index (posledni) definujici instrukce
} TempInfo;

// Zapisuje instrukce do res (promenna/docasna)?
static bool writes_res(IrOp op) {
  switch (op) {
  case IR_MOVE:
  case IR_ADD:
  case IR_SUB:
  case IR_MUL:
  case IR_DIV:
  case IR_IDIV:
  case IR_CONCAT:
  case IR_LT:
  case IR_GT:
  case IR_EQ:
  case IR_NOT:
  case IR_INT2FLOAT:
  case IR_FLOAT2INT:
  case IR_CALL:
  case IR_CALL_BUILTIN:
    return true;
  default:
    return false;
  }
}

// Ma instrukce vedlejsi efekt? (volani nelze odstranit)
static bool is_pure(IrOp op) {
  return writes_res(op) && op != IR_CALL && op != IR_CALL_BUILTIN;
}

// Je a1/a2 hodnota (ne navesti/jmeno funkce/id vestavene funkce)?
static bool a1_is_value(IrOp op) {
  return op != IR_LABEL && op != IR_JUMP && op != IR_FUNC_BEGIN &&
         op != IR_CALL && op != IR_CALL_BUILTIN && op != IR_NOP;
}

static bool a2_is_value(IrOp op) {
  // [AI] Claude (Anthropic): PARAM nese v a2 typ argumentu (DataType)
  return op != IR_CALL && op != IR_CALL_BUILTIN && op != IR_NOP &&
         op != IR_PARAM;
}

static void make_nop(IrInstr *in) {
  ir_opd_free(&in->res);
  ir_opd_free(&in->a1);
  ir_opd_free(&in->a2);
  in->op = IR_NOP;
}

// Nahradi instrukci za "MOVE res, value" (value se zkopiruje)
static int make_move(IrInstr *in, const IrOperand *value) {
  IrOperand copy;
  if (ir_opd_dup(value, &copy) != ERR_OK) {
    return ERR_INTERNAL;
  }
  ir_opd_free(&in->a1);
  ir_opd_free(&in->a2);
  in->op = IR_MOVE;
  in->a1 = copy;
  return ERR_OK;
}

// Spocita definice a pouziti docasnych promennych
static TempInfo *collect_temps(const IrProgram *prog) {
  size_t n = (size_t)prog->temp_count + 1;
  TempInfo *info = (TempInfo *)calloc(n, sizeof(TempInfo));
  if (info == NULL) {
    return NULL;
  }
  for (size_t i = 0; i < prog->len; i++) {
    const IrInstr *in = &prog->code[i];
    if (writes_res(in->op) && in->res.kind == IR_OPD_TEMP) {
      info[in->res.val.i].defs++;
      info[in->res.val.i].def_i = i;
    }
    if (a1_is_value(in->op) && in->a1.kind == IR_OPD_TEMP) {
      info[in->a1.val.i].uses++;
    }
    if (a2_is_value(in->op) && in->a2.kind == IR_OPD_TEMP) {
      info[in->a2.val.i].uses++;
    }
  }
  return info;
}

/* ---------------- Skladani konstant ---------------- */

static bool add_ok(int64_t a, int64_t b) {
  return !((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b));
}

static bool sub_ok(int64_t a, int64_t b) {
  return !((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b));
}

static bool mul_ok(int64_t a, int64_t b) {
  if (a == 0 || b == 0) {
    return true;
  }
  if ((a == -1 && b == INT64_MIN) || (b == -1 && a == INT64_MIN)) {
    return false;
  }
  int64_t r = (int64_t)((uint64_t)a * (uint64_t)b);
  return r / b == a;
}

// Porovnani dvou konstant stejneho druhu: <0, 0, >0
static int const_cmp(const IrOperand *x, const IrOperand *y) {
  switch (x->kind) {
  case IR_OPD_INT:
    return (x->val.i > y->val.i) - (x->val.i < y->val.i);
  case IR_OPD_DOUBLE:
    return (x->val.d > y->val.d) - (x->val.d < y->val.d);
  case IR_OPD_STRING:
    return strcmp(x->val.s, y->val.s);
  case IR_OPD_BOOL:
    return (int)x->val.b - (int)y->val.b;
  default:
    return 0; // nil == nil
  }
}

// Pokusi se vyhodnotit instrukci s konstantnimi operandy.
// Vraci true a vysledek v *out, pokud to lze bezpecne udelat.
static bool eval_const(const IrInstr *in, IrOperand *out, char **str_buf) {
  const IrOperand *x = &in->a1, *y = &in->a2;
  *str_buf = NULL;

  if (in->op == IR_INT2FLOAT && x->kind == IR_OPD_INT) {
    *out = ir_double((double)x->val.i);
    return true;
  }
  if (in->op == IR_FLOAT2INT && x->kind == IR_OPD_DOUBLE &&
      isfinite(x->val.d) && x->val.d > -9.2e18 && x->val.d < 9.2e18) {
    *out = ir_int((int64_t)x->val.d); // oseknuti k nule jako v C
    return true;
  }
  if (in->op == IR_NOT && x->kind == IR_OPD_BOOL) {
    *out = ir_bool(!x->val.b);
    return true;
  }
  if (!ir_is_const(x) || !ir_is_const(y) || x->kind != y->kind) {
    return false;
  }

  if (x->kind == IR_OPD_INT) {
    int64_t a = x->val.i, b = y->val.i;
    switch (in->op) {
    case IR_ADD:
      if (!add_ok(a, b))
        return false;
      *out = ir_int(a + b);
      return true;
    case IR_SUB:
      if (!sub_ok(a, b))
        return false;
      *out = ir_int(a - b);
      return true;
    case IR_MUL:
      if (!mul_ok(a, b))
        return false;
      *out = ir_int(a * b);
      return true;
    case IR_IDIV: // Deleni nulou nechame na behovou chybu interpretu
      if (b == 0 || (a == INT64_MIN && b == -1))
        return false;
      *out = ir_int(a / b); // C99+: zaokrouhleni k nule
      return true;
    default:
      break;
    }
  } else if (x->kind == IR_OPD_DOUBLE) {
    double a = x->val.d, b = y->val.d;
    switch (in->op) {
    case IR_ADD:
      *out = ir_double(a + b);
      return true;
    case IR_SUB:
      *out = ir_double(a - b);
      return true;
    case IR_MUL:
      *out = ir_double(a * b);
      return true;
    case IR_DIV: // Pri deleni nulou rozhoduje az interpret (chyba 57)
      if (b == 0.0)
        return false;
      *out = ir_double(a / b);
      return true;
    default:
      break;
    }
  } else if (x->kind == IR_OPD_STRING && in->op == IR_CONCAT) {
    size_t la = strlen(x->val.s), lb = strlen(y->val.s);
    char *s = (char *)malloc(la + lb + 1);
    if (s == NULL) {
      return false; // Neoptimalizovat neni chyba
    }
    memcpy(s, x->val.s, la);
    memcpy(s + la, y->val.s, lb + 1);
    *str_buf = s;
    *out = ir_string(s);
    return true;
  }

  switch (in->op) {
  case IR_EQ:
    *out = ir_bool(const_cmp(x, y) == 0);
    return true;
  case IR_LT:
    if (x->kind == IR_OPD_BOOL || x->kind == IR_OPD_NIL)
      return false; // Interpret by skoncil chybou 53, nechame mu to
    *out = ir_bool(const_cmp(x, y) < 0);
    return true;
  case IR_GT:
    if (x->kind == IR_OPD_BOOL || x->kind == IR_OPD_NIL)
      return false;
    *out = ir_bool(const_cmp(x, y) > 0);
    return true;
  default:
    return false;
  }
}

static bool is_int(const IrOperand *o, int64_t v) {
  return o->kind == IR_OPD_INT && o->val.i == v;
}

static int pass_fold(IrProgram *prog, bool *changed) {
  for (size_t i = 0; i < prog->len; i++) {
    IrInstr *in = &prog->code[i];

    // Podmineny skok s konstantami: bud JUMP, nebo nic
    if ((in->op == IR_JUMPIFEQ || in->op == IR_JUMPIFNEQ) &&
        ir_is_const(&in->a1) && ir_is_const(&in->a2) &&
        in->a1.kind == in->a2.kind) {
      bool eq = const_cmp(&in->a1, &in->a2) == 0;
      if (eq == (in->op == IR_JUMPIFEQ)) {
        in->op = IR_JUMP; // JUMP pouziva navesti v a1
        ir_opd_free(&in->a1);
        ir_opd_free(&in->a2);
        in->a1 = in->res;
        in->res = ir_none();
      } else {
        make_nop(in);
      }
      *changed = true;
      continue;
    }

    if (!is_pure(in->op) || in->op == IR_MOVE) {
      continue;
    }

    IrOperand value;
    char *buf;
    if (eval_const(in, &value, &buf)) {
      int err = make_move(in, &value);
      free(buf);
      if (err != ERR_OK) {
        return err;
      }
      *changed = true;
      continue;
    }

    // Algebraicke zjednoduseni jen pro Int (u Double by se zmenilo -0.0)
    const IrOperand *keep = NULL;
    if (in->op == IR_ADD && is_int(&in->a2, 0)) {
      keep = &in->a1;
    } else if (in->op == IR_ADD && is_int(&in->a1, 0)) {
      keep = &in->a2;
    } else if (in->op == IR_SUB && is_int(&in->a2, 0)) {
      keep = &in->a1;
    } else if (in->op == IR_MUL && is_int(&in->a2, 1)) {
      keep = &in->a1;
    } else if (in->op == IR_MUL && is_int(&in->a1, 1)) {
      keep = &in->a2;
    } else if (in->op == IR_IDIV && is_int(&in->a2, 1)) {
      keep = &in->a1;
    }
    if (keep != NULL) {
      // make_move si hodnotu zkopiruje drive, nez a1/a2 uvolni
      if (make_move(in, keep) != ERR_OK) {
        return ERR_INTERNAL;
      }
      *changed = true;
    }
  }
  return ERR_OK;
}

/* ---------------- Propagace a slouceni ---------------- */

// Nahradi pouziti docasne promenne id hodnotou value
static int replace_uses(IrProgram *prog, int64_t id, const IrOperand *value) {
  for (size_t i = 0; i < prog->len; i++) {
    IrInstr *in = &prog->code[i];
    IrOperand *slots[2] = {a1_is_value(in->op) ? &in->a1 : NULL,
                           a2_is_value(in->op) ? &in->a2 : NULL};
    for (int k = 0; k < 2; k++) {
      if (slots[k] != NULL && slots[k]->kind == IR_OPD_TEMP &&
          slots[k]->val.i == id) {
        if (ir_opd_dup(value, slots[k]) != ERR_OK) {
          return ERR_INTERNAL;
        }
      }
    }
  }
  return ERR_OK;
}

static int pass_propagate(IrProgram *prog, bool *changed) {
  TempInfo *info = collect_temps(prog);
  if (info == NULL) {
    return ERR_INTERNAL;
  }
  int err = ERR_OK;
  for (int64_t id = 0; id < prog->temp_count && err == ERR_OK; id++) {
    if (info[id].defs != 1 || info[id].uses == 0) {
      continue;
    }
    IrInstr *def = &prog->code[info[id].def_i];
    if (def->op == IR_MOVE && ir_is_const(&def->a1)) {
      IrOperand value;
      err = ir_opd_dup(&def->a1, &value);
      if (err == ERR_OK) {
        err = replace_uses(prog, id, &value);
        ir_opd_free(&value);
        *changed = true;
      }
    }
  }
  free(info);
  return err;
}

// "t = a op b; MOVE x, t" -> "x = a op b" (t prirazena i pouzita jednou)
static int pass_coalesce(IrProgram *prog, bool *changed) {
  TempInfo *info = collect_temps(prog);
  if (info == NULL) {
    return ERR_INTERNAL;
  }
  for (size_t i = 0; i + 1 < prog->len; i++) {
    IrInstr *def = &prog->code[i];
    if (!writes_res(def->op) || def->res.kind != IR_OPD_TEMP) {
      continue;
    }
    size_t j = i + 1;
    while (j < prog->len && prog->code[j].op == IR_NOP) {
      j++;
    }
    if (j == prog->len) {
      break;
    }
    IrInstr *mv = &prog->code[j];
    int64_t id = def->res.val.i;
    if (mv->op == IR_MOVE && mv->a1.kind == IR_OPD_TEMP &&
        mv->a1.val.i == id && info[id].defs == 1 && info[id].uses == 1) {
      def->res = mv->res; // prevezme vlastnictvi jmena
      mv->res = ir_none();
      make_nop(mv);
      *changed = true;
    }
  }
  free(info);
  return ERR_OK;
}

/* ---------------- Mrtvy kod ---------------- */

static int pass_dead(IrProgram *prog, bool *changed) {
  TempInfo *info = collect_temps(prog);
  if (info == NULL) {
    return ERR_INTERNAL;
  }
  for (size_t i = 0; i < prog->len; i++) {
    IrInstr *in = &prog->code[i];
    if (!writes_res(in->op) || in->res.kind != IR_OPD_TEMP ||
        info[in->res.val.i].uses != 0) {
      continue;
    }
    // [AI] Doplneno AI nastrojem Claude
    bool may_trap = (in->op == IR_IDIV || in->op == IR_DIV) &&
                    !((in->a2.kind == IR_OPD_INT && in->a2.val.i != 0) ||
                      (in->a2.kind == IR_OPD_DOUBLE && in->a2.val.d != 0.0));
    if (is_pure(in->op) && !may_trap) {
      make_nop(in);
    } else if (is_pure(in->op)) {
      continue; // Vysledek se nepouzije, ale deleni se provest musi
    } else {
      in->res = ir_none(); // Volani zustava, vysledek se zahodi
    }
    *changed = true;
  }
  free(info);
  return ERR_OK;
}

static bool label_used(const IrProgram *prog, const IrOperand *label) {
  for (size_t i = 0; i < prog->len; i++) {
    const IrInstr *in = &prog->code[i];
    if ((in->op == IR_JUMP && ir_opd_equal(&in->a1, label)) ||
        ((in->op == IR_JUMPIFEQ || in->op == IR_JUMPIFNEQ) &&
         ir_opd_equal(&in->res, label))) {
      return true;
    }
  }
  return false;
}

static int pass_jumps(IrProgram *prog, bool *changed) {
  // Nepouzita navesti (jen generovana; funkce maji FUNC_BEGIN)
  for (size_t i = 0; i < prog->len; i++) {
    IrInstr *in = &prog->code[i];
    if (in->op == IR_LABEL && !label_used(prog, &in->a1)) {
      make_nop(in);
      *changed = true;
    }
  }

  for (size_t i = 0; i < prog->len; i++) {
    IrInstr *in = &prog->code[i];
    if (in->op != IR_JUMP && in->op != IR_RETURN) {
      continue;
    }
    // JUMP L, za kterym (pres NOP a navesti) nasleduje LABEL L
    if (in->op == IR_JUMP) {
      for (size_t j = i + 1;
           j < prog->len &&
           (prog->code[j].op == IR_NOP || prog->code[j].op == IR_LABEL);
           j++) {
        if (prog->code[j].op == IR_LABEL &&
            ir_opd_equal(&prog->code[j].a1, &in->a1)) {
          make_nop(in);
          *changed = true;
          break;
        }
      }
      if (in->op == IR_NOP) {
        continue;
      }
    }
    // Nedosazitelny kod az po nejblizsi navesti / konec funkce.
    // DEFVAR nechavame, generator je stejne presouva na zacatek funkce.
    for (size_t j = i + 1; j < prog->len; j++) {
      IrOp op = prog->code[j].op;
      if (op == IR_LABEL || op == IR_FUNC_BEGIN || op == IR_FUNC_END) {
        break;
      }
      if (op != IR_NOP && op != IR_DEFVAR) {
        make_nop(&prog->code[j]);
        *changed = true;
      }
    }
  }
  return ERR_OK;
}

// Odstrani NOP instrukce z pole
static void compact(IrProgram *prog) {
  size_t w = 0;
  for (size_t r = 0; r < prog->len; r++) {
    if (prog->code[r].op != IR_NOP) {
      prog->code[w++] = prog->code[r];
    }
  }
  prog->len = w;
}

int ir_optimize(IrProgram *prog, unsigned flags) {
  if (prog->error != ERR_OK) {
    return prog->error;
  }
  bool changed = true;
  for (int round = 0; changed && round < OPT_MAX_ROUNDS; round++) {
    changed = false;
    int err = ERR_OK;
    if (err == ERR_OK && (flags & OPT_FOLD))
      err = pass_fold(prog, &changed);
    if (err == ERR_OK && (flags & OPT_PROPAGATE))
      err = pass_propagate(prog, &changed);
    if (err == ERR_OK && (flags & OPT_DEAD))
      err = pass_dead(prog, &changed);
    if (err == ERR_OK && (flags & OPT_COALESCE))
      err = pass_coalesce(prog, &changed);
    if (err == ERR_OK && (flags & OPT_JUMPS))
      err = pass_jumps(prog, &changed);
    if (err != ERR_OK) {
      prog->error = err;
      return err;
    }
  }
  compact(prog);
  return ERR_OK;
}
