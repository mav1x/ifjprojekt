// Projekt: Implementace prekladace imperativniho jazyka IFJ26
// Autor: Ondrej Lukes (xlogin00)
// Poznamka: Testy byly generovane pomoci AI.

import ifj26.*

@main def run(): Unit =
    val a = readInt()
    print(a)
    print("|")
    val s = readLine()
    print(s)
    val d = readDouble()
    val ds = toStr(d)
    print(ds)
    print("|")
    val bad = readInt()
    print(bad)
    print("|")
    val e = readLine()
    print(e)
    print("|")
    val e2 = readInt()
    print(e2)
    print("|")
    val e3 = readDouble()
    val e3s = toStr(e3)
    print(e3s)
