// Projekt: Implementace prekladace imperativniho jazyka IFJ26
// Autor: Ondrej Lukes (xlogin00)
// Poznamka: Testy byly generovane pomoci AI.

import ifj26.*
def f(): Int =
    if 1 < 2 then
        1
    else
        2
@main def run(): Unit =
    val x = f()
    print(x)
