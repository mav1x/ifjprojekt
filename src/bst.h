/**
 * @file bst.h
 * @brief Rozhraní výškově vyváženého binárního vyhledávacího stromu (AVL).
 *
 * Projekt: IFJ26
 * Autor: Jakub Čížek (xcizekj00)
 * Poznámka: Nástroj generativní AI (Google Gemini) byl využit pro pomoc při
 *           generování dokumentačních komentářů, návrhu jednotkových testů a
 *           konzultaci okrajových případů.
 */

#ifndef BST_H
#define BST_H

#include <stdbool.h>

/**
 * @struct bst_node
 * @brief Uzel výškově vyváženého binárního vyhledávacího stromu (AVL).
 */
typedef struct bst_node {
  char *key;              /**< Dynamicky alokovaný řetězec klíče */
  void *data;             /**< Ukazatel na data přidružená ke klíči */
  int height;             /**< Výška podstromu (list má výšku 1) */
  struct bst_node *left;  /**< Levý potomek */
  struct bst_node *right; /**< Pravý potomek */
} BSTNode;

/**
 * @brief Inicializuje ukazatel na kořen stromu.
 * @param root Ukazatel na kořen stromu.
 */
void bst_init(BSTNode **root);

/**
 * @brief Vyhledá záznam ve stromu podle klíče.
 * @param root Kořen stromu.
 * @param key Hledaný klíč.
 * @return Ukazatel na data při nálezu, jinak NULL.
 */
void *bst_search(BSTNode *root, const char *key);

/**
 * @brief Vloží nový prvek do AVL stromu a provede jeho vyvážení.
 * @param root Ukazatel na kořen stromu.
 * @param key Klíč vkládaného prvku (funkce si vytvoří vlastní kopii).
 * @param data Ukazatel na data vkládaného prvku.
 * @param already_exists Výstupní příznak nastavený na true, pokud klíč již
 * existuje.
 * @return true při úspěchu (nebo existenci klíče), false při chybě alokace
 * paměti.
 */
bool bst_insert(BSTNode **root, const char *key, void *data,
                bool *already_exists);

/**
 * @brief Rekurzivně zruší celý strom a uvolní veškerou alokovanou paměť.
 * @param root Ukazatel na kořen stromu.
 * @param free_data Volitelný callback pro uvolnění dat v uzlech (může být
 * NULL).
 */
void bst_dispose(BSTNode **root, void (*free_data)(void *));

#endif // BST_H