// Projekt: Implementace prekladace imperativniho jazyka IFJ26
// Autor: Ondrej Lukes (xlogin00)
// Poznamka: Testy byly generovane pomoci AI.

import ifj26.*
def f(x: Int): Int =
    if x < 0 then
        return 0
    else
        return x
@main def run(): Unit =
    val y = f(3)
    print(y)
