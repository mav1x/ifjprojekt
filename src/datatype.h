/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef DATATYPE_H
#define DATATYPE_H

// Datove typy jazyka IFJ26
typedef enum {
  TYPE_INT,    // Int
  TYPE_DOUBLE, // Double
  TYPE_STRING, // String
  TYPE_UNIT,   // Unit, jedina hodnota ()
  TYPE_ANY     // Zastupny typ parametru vestavenych funkci
} DataType;

#endif // DATATYPE_H
