// Projekt: Implementace prekladace imperativniho jazyka IFJ26
// Autor: Ondrej Lukes (xlogin00)
// Poznamka: Testy byly generovane pomoci AI.

import ifj26.*

@main def run(): Unit =
    val s = "Hello"
    val len = strLength(s)
    print(len)
    print("|")
    val e = strLength("")
    print(e)
    print("|")
    val sub = subStr(s, 1, 4)
    print(sub)
    print("|")
    val all = subStr(s, 0, 5)
    print(all)
    print("|")
    val empty = subStr(s, 2, 2)
    print(empty)
    print("|")
    val o = ord(s, 0)
    print(o)
    print("|")
    val o2 = ord(s, 5)
    print(o2)
    print("|")
    val m = 0 - 1
    val o3 = ord(s, m)
    print(o3)
    print("|")
    val o4 = ord("", 0)
    print(o4)
    print("|")
    val c = chr(65)
    print(c)
    print("|")
    val nl = chr(10)
    print(nl)
