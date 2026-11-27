// Projekt: Implementace prekladace imperativniho jazyka IFJ26
// Autor: Ondrej Lukes (xlogin00)
// Poznamka: Testy byly generovane pomoci AI.

import ifj26.*
def a(n: Int) = b(n)
def b(n: Int) = a(n)
@main def run(): Unit =
    val x = a(1)
