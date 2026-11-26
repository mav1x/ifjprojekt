// Projekt: Implementace prekladace imperativniho jazyka IFJ26
// Autor: Ondrej Lukes (xlogin00)
// Poznamka: Testy byly generovane pomoci AI.

import ifj26.*

def reverse(s: String): String =
    var i = strLength(s)
    var out = ""
    while i > 0 do
        i = i - 1
        val j = i + 1
        val c = subStr(s, i, j)
        out = out + c
    out

@main def run(): Unit =
    val r = reverse("abcde")
    print(r)
    print("\n")
    var k = 97
    while k < 102 do
        val ch = chr(k)
        print(ch)
        k = k + 1
    print("\n")
