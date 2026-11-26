// Projekt: Implementace prekladace imperativniho jazyka IFJ26
// Autor: Ondrej Lukes (xlogin00)
// Poznamka: Testy byly generovane pomoci AI.

import ifj26.*

@main def run(): Unit =
    val a = toStr(42)
    print(a)
    print("|")
    val b = toStr(3.14159)
    print(b)
    print("|")
    val c = toStr("text")
    print(c)
    print("|")
    val d = toStr(())
    print(d)
    print("|")
    val n = 0 - 5
    val e = toStr(n)
    print(e)
    print("|")
    val q = 1.0 / 3.0
    val f = toStr(q)
    print(f)
