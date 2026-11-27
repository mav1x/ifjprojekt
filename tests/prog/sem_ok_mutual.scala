// Projekt: Implementace prekladace imperativniho jazyka IFJ26
// Autor: Ondrej Lukes (xlogin00)
// Poznamka: Testy byly generovane pomoci AI.

import ifj26.*
@main def run(): Unit =
    val a = isEven(10)
    print(a)
    val b = isEven(7)
    print(b)
def isEven(n: Int): Int =
    if n == 0 then
        return 1
    else
        val m = n - 1
        return isOdd(m)
def isOdd(n: Int): Int =
    if n == 0 then
        return 0
    else
        val m = n - 1
        return isEven(m)
