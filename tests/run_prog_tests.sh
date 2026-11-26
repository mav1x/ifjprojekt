#!/bin/sh
# Projekt: Implementace prekladace imperativniho jazyka IFJ26
# Autor: Ondrej Lukes (xlogin00)
# Poznamka: Testy byly generovane pomoci AI.

# Pouziti: IFJ26=./ifj26 IC26INT=/cesta/k/ic26int sh tests/run_prog_tests.sh [adresar]
IFJ26=${IFJ26:-./ifj26}
IC26INT=${IC26INT:-ic26int}
DIR=${1:-$(dirname "$0")/prog}

if [ ! -x "$IFJ26" ]; then
  echo "Prekladac '$IFJ26' nenalezen. Spustte make nebo nastavte IFJ26." >&2
  exit 2
fi
if ! command -v "$IC26INT" >/dev/null 2>&1 && [ ! -x "$IC26INT" ]; then
  echo "Interpret '$IC26INT' nenalezen. Nastavte IC26INT=/cesta/k/ic26int." >&2
  exit 2
fi

pass=0
fail=0
tmp_code=$(mktemp)
tmp_out=$(mktemp)
trap 'rm -f "$tmp_code" "$tmp_out"' EXIT

for src in "$DIR"/*.scala; do
  [ -e "$src" ] || continue
  base=${src%.scala}
  name=$(basename "$base")

  input=/dev/null
  [ -f "$base.in" ] && input="$base.in"

  expected_rc=0
  [ -f "$base.rc" ] && expected_rc=$(tr -d ' \r\n' <"$base.rc")

  # Chyba prekladu (1-10, 99) je vysledkem testu, interpret se nespousti
  "$IFJ26" <"$src" >"$tmp_code" 2>/dev/null
  rc=$?
  ran=0
  if [ "$rc" -eq 0 ]; then
    "$IC26INT" "$tmp_code" <"$input" >"$tmp_out" 2>/dev/null
    rc=$?
    ran=1
  fi

  ok=1
  if [ "$rc" -ne "$expected_rc" ]; then
    echo "FAIL $name: navratovy kod $rc, ocekavan $expected_rc"
    ok=0
  fi
  if [ "$ran" -eq 1 ] && [ -f "$base.out" ] && ! cmp -s "$tmp_out" "$base.out"; then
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

echo "Testy programu IFJ26: $pass uspesnych, $fail neuspesnych"
[ "$fail" -eq 0 ]
