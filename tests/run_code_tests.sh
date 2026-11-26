#!/bin/sh
# Projekt: Implementace prekladace imperativniho jazyka IFJ26
# Autor: Ondrej Lukes (xlogin00)
# Poznamka: Testy byly generovane pomoci AI.

# Pouziti: IC26INT=/cesta/k/ic26int sh tests/run_code_tests.sh [adresar]
IC26INT=${IC26INT:-ic26int}
DIR=${1:-$(dirname "$0")/code}

if ! command -v "$IC26INT" >/dev/null 2>&1 && [ ! -x "$IC26INT" ]; then
  echo "Interpret '$IC26INT' nenalezen. Nastavte IC26INT=/cesta/k/ic26int." >&2
  exit 2
fi

pass=0
fail=0
tmp_out=$(mktemp)
trap 'rm -f "$tmp_out"' EXIT

for code in "$DIR"/*.code; do
  [ -e "$code" ] || continue
  base=${code%.code}
  name=$(basename "$base")

  input=/dev/null
  [ -f "$base.in" ] && input="$base.in"

  expected_rc=0
  [ -f "$base.rc" ] && expected_rc=$(tr -d ' \r\n' <"$base.rc")

  "$IC26INT" "$code" <"$input" >"$tmp_out" 2>/dev/null
  rc=$?

  ok=1
  if [ "$rc" -ne "$expected_rc" ]; then
    echo "FAIL $name: navratovy kod $rc, ocekavan $expected_rc"
    ok=0
  fi
  if [ -f "$base.out" ] && ! cmp -s "$tmp_out" "$base.out"; then
    echo "FAIL $name: rozdilny vystup"
    diff "$base.out" "$tmp_out" | head -20
    ok=0
  fi

  if [ "$ok" -eq 1 ]; then
    pass=$((pass + 1))
  else
    fail=$((fail + 1))
  fi
done

echo "Testy IFJcode26: $pass uspesnych, $fail neuspesnych"
[ "$fail" -eq 0 ]
