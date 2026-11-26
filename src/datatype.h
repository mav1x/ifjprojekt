/**
 * Projekt: Implementace prekladace imperativniho jazyka IFJ26
 * Autor: Ondrej Lukes (xlogin00)
 */

#ifndef DATATYPE_H
#define DATATYPE_H

// Datove typy jazyka IFJ26 (spolecne pro semantiku a generator kodu)
typedef enum {
  TYPE_INT,    // Int
  TYPE_DOUBLE, // Double
  TYPE_STRING, // String
  TYPE_UNIT,   // Unit, jedina hodnota ()
  TYPE_BOOL,   // Boolean, vysledek relacniho vyrazu
  TYPE_UNKNOWN // Typ neznamy nebo Any (parametr vestavene funkce)
} DataType;

#endif // DATATYPE_H
