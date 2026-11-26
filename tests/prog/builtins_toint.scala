// Projekt: Implementace prekladace imperativniho jazyka IFJ26
// Autor: Ondrej Lukes (xlogin00)
// Poznamka: Testy byly generovane pomoci AI.

import ifj26.*

@main def run(): Unit =
    val a = toInt(3.99)
    print(a)
    print("|")
    val neg = 0.0 - 2.7
    val b = toInt(neg)
    print(b)
    print("|")
    val c = toInt(5)
    print(c)
    print("|")
    val big = 1e3
    val d = toInt(big)
    print(d)
