// Projekt: Implementace prekladace imperativniho jazyka IFJ26
// Autor: Ondrej Lukes (xlogin00)
// Poznamka: Testy byly generovane pomoci AI.

import ifj26.*
def f(x: Int): Int =
    if x < 5 then
        val x = 10
        return x
    else
        return x
@main def run(): Unit =
    val r = f(1)
    print(r)
    val q = f(7)
    print(q)
