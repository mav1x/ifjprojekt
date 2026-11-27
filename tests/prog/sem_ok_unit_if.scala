// Projekt: Implementace prekladace imperativniho jazyka IFJ26
// Autor: Ondrej Lukes (xlogin00)
// Poznamka: Testy byly generovane pomoci AI.

import ifj26.*
def f(x: Int): Unit =
    if x < 0 then
        print(1)
    else
        print(2)
@main def run(): Unit =
    f(3)
