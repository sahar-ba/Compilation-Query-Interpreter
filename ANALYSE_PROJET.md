# Analyse du projet MiniQuery

MiniQuery est un mini-interpréteur d'un langage de requêtes inspiré de SQL (avec `SELECT / FROM / WHERE`) enrichi de constructions impératives (`LET`, `IF`, `FOR`, `REPEAT`, `PRINT`). Le pipeline est classique : **source → lexer → parser → AST → exécuteur** (interpréteur à parcours d'arbre). Tout le traitement est écrit en C++17.

---

## 1. Structure générale (phases)

Le fichier `src/main.cpp` orchestre explicitement 5 phases (voir les `step(…)` entre les lignes 170 et 270) :

| Phase | Nom | Fichier(s) principal(aux) |
|------:|-----|---------------------------|
| 0 | Lecture du fichier source `.mq` | `main.cpp` (`readFile`) |
| 1 | Analyse lexicale (tokenisation) | `lexer.cpp`, `lexer.h`, `token.cpp`, `token.h` |
| 2 | Analyse syntaxique (parsing → AST) | `parser.cpp`, `parser.h`, `ast.h` |
| 3 | Chargement des tables CSV | `executor.cpp` (`loadCSV`) + `main.cpp` (`autoLoadCSV`) |
| 4 | Analyse sémantique + Exécution (tree-walking) | `executor.cpp`, `executor.h` |

---

## 2. Explication fichier par fichier

### `src/token.h` / `src/token.cpp`
Définit l'énumération `TokenType` (mots-clés `SELECT/FROM/WHERE/LET/IF/FOR/IN/REPEAT/PRINT/AND/OR/NOT`, littéraux `IDENTIFIER/NUMBER/STRING`, opérateurs `== != < > <= >= + - * /`, ponctuation `, ( ) { } = .`, et les marqueurs spéciaux `END_OF_FILE / UNKNOWN`) ainsi que la structure `Token { type, value, line }`. Le `.cpp` ne contient qu'une fonction utilitaire `tokenTypeName(TokenType)` pour l'affichage.

### `src/lexer.h` / `src/lexer.cpp` — **Phase 1 : analyseur lexical**
Implémente la classe `Lexer` qui parcourt la chaîne source caractère par caractère :
- `skipWhitespaceAndComments()` ignore les espaces et les commentaires `-- …`.
- `readIdentifierOrKeyword()` lit un mot, le convertit en majuscules et le compare au dictionnaire `KEYWORDS` pour distinguer mot-clé vs. `IDENTIFIER`.
- `readNumber()` accepte entiers et flottants (un seul `.`).
- `readString()` gère les chaînes `"…"` et lève `LexicalError` si elles ne sont pas fermées.
- `readOperator()` gère les opérateurs simples et composés (`<=`, `>=`, `!=`, `==`).
- La méthode `tokenize()` produit le `vector<Token>` terminé par `END_OF_FILE`.
Les erreurs lexicales sont remontées via `LexicalError` (caractère inconnu, chaîne non terminée).

### `src/ast.h` — Définition de l'AST
Définit la hiérarchie des nœuds (pas de `.cpp`, tout est inline) :
- **Expressions** : `Expr` (base abstraite), `NumberExpr`, `StringExpr`, `IdentifierExpr`, `FieldAccessExpr` (`table.col`), `BinaryExpr`, `UnaryExpr`.
- **Instructions** : `Stmt` (base), `SelectStmt`, `LetStmt`, `IfStmt`, `ForStmt`, `RepeatStmt`, `PrintStmt`.
- `Program` : racine contenant le vecteur des instructions.
Chaque nœud possède un `toString()` pour le débogage.

### `src/parser.h` / `src/parser.cpp` — **Phase 2 : analyseur syntaxique**
Construit l'AST à partir du flux de tokens. Le parser expose :
- Les utilitaires `current()`, `peek()`, `consume()`, `check()`, `match()`, `expect()`.
- `parse()` qui boucle sur `parseStatement()` jusqu'à `END_OF_FILE`.
- `parseStatement()` aiguille selon le mot-clé courant vers `parseSelect / parseLet / parseIf / parseFor / parseRepeat / parsePrint`.
- `parseBlock()` lit une séquence d'instructions entre `{` et `}`.
- La cascade d'expressions : `parseExpr → parseOrExpr → parseAndExpr → parseNotExpr → parseComparison → parseAddSub → parseMulDiv → parseUnary → parsePrimary`. Cette hiérarchie encode directement la **précédence** des opérateurs (OR < AND < NOT < comparaison < +/- < */÷ < unaire < primaire).
Toute incohérence lève `SyntaxError` avec la ligne en cause.

### `src/executor.h` / `src/executor.cpp` — **Phases 3 et 4 : chargement + analyse sémantique + exécution**
- `Value = variant<double, string>` et quelques helpers (`valueToString`, `valueToBool`).
- `Table { name, columns, rows }` stocke les données CSV en mémoire.
- `loadCSV(file, name)` **Phase 3** : ouvre le CSV, interprète la 1ère ligne comme en-têtes, essaie de convertir chaque cellule en `double` sinon la laisse en `string`.
- `execute(Program)` itère sur les instructions ; `execStmt` dispatche via `dynamic_cast` sur le nœud concret.
- `execLet / execIf / execFor / execRepeat / execPrint / execSelect` implémentent la sémantique de chaque construction.
- `evalExpr` est l'évaluateur d'expressions (gère `NumberExpr / StringExpr / IdentifierExpr / FieldAccessExpr / UnaryExpr / BinaryExpr`, avec court-circuit pour `AND`/`OR` et concaténation si l'un des opérandes de `+` est une string).
- **Analyse sémantique** : vérifications effectuées juste avant/pendant l'exécution — existence de la table (`execSelect`, `execFor`), existence des colonnes ou des variables (`execSelect`, `resolveIdentifier`), cohérence de types dans les opérations arithmétiques/comparaisons, division par zéro. Les erreurs lèvent `SemanticError`.
- `vlog(...)` produit la trace pédagogique colorée en mode `--verbose`.

### `src/main.cpp` — Orchestration
Gère les options (`--verbose`, `--tokens`, `--csv file:table`), lit le fichier source, puis enchaîne les 5 phases en affichant bannières et tableaux de tokens. Il charge aussi automatiquement tous les CSV présents dans le même dossier que la requête (`autoLoadCSV`). Les erreurs sont interceptées (`LexicalError`, `SyntaxError`, `SemanticError`, `std::exception`) et rapportées avec leur phase.

### `Makefile`
Compile tous les `.cpp` en un seul binaire `miniquery` avec `g++ -std=c++17 -Wall -Wextra -O2`.

### `data/` et `queries/`
- `data/` contient les CSV de test (`students.csv`, `products.csv`).
- `queries/` contient les scripts MiniQuery de démonstration (`test1_basic.mq` à `test9_full.mq`) et trois fichiers d'erreur (`error_lexical.mq`, `error_syntax.mq`, `error_semantic.mq`) pour valider le traitement de chaque type d'erreur.

---

## 3. Analyse syntaxique : ascendante ou descendante ?

### → **Analyse DESCENDANTE (top-down) — plus précisément un *recursive-descent parser*.**

Preuves dans `parser.cpp` :
- À chaque non-terminal de la grammaire correspond **une fonction récursive** : `parseStatement`, `parseSelect`, `parseLet`, `parseIf`, `parseFor`, `parseRepeat`, `parsePrint`, `parseBlock`, `parseExpr`, `parseOrExpr`, `parseAndExpr`, `parseNotExpr`, `parseComparison`, `parseAddSub`, `parseMulDiv`, `parseUnary`, `parsePrimary`.
- Le parsing commence à la racine (`parse()` qui appelle `parseStatement`) et développe l'arbre **de la racine vers les feuilles** — c'est la définition même d'une analyse descendante.
- Il s'agit d'un parseur **prédictif à 1 token de lookahead (LL(1))** : la décision de la production à appliquer se fait uniquement à partir de `current().type` (méthodes `check()` et `match()`), sans retour arrière (*no backtracking*).
- Aucune table d'analyse de type LR / SLR / LALR, aucune pile d'états, aucun *shift/reduce*. Ces éléments seraient présents dans une analyse **ascendante**.

Ce n'est donc **pas** une analyse ascendante (*bottom-up*) comme le fait Yacc/Bison.

---

## 4. Utilisation des ensembles PREMIER (FIRST) et SUIVANT (FOLLOW)

### PREMIER (FIRST) : **oui, implicitement.**
Le parseur utilise en permanence les ensembles PREMIER, mais ils sont **codés en dur** (ils ne sont pas calculés automatiquement par un générateur). Exemples :
- `parseStatement()` (ligne 44) fait un `switch` sur `current().type` :
  - `case SELECT` → `parseSelect()` — traduit `PREMIER(SelectStmt) = { SELECT }`
  - `case LET`    → `parseLet()`    — `PREMIER(LetStmt) = { LET }`
  - `case IF / FOR / REPEAT / PRINT` → fonctions correspondantes.
  - C'est exactement la table de décision LL(1) fondée sur PREMIER.
- `parseSelect()` teste `check(STAR)` pour choisir entre `*` et la liste d'expressions — c'est `PREMIER(colonne) ∋ STAR` vs. `PREMIER(expr)`.
- Les boucles d'expressions (`parseOrExpr`, `parseAndExpr`, `parseAddSub`, `parseMulDiv`) utilisent `check(OR)`, `check(AND)`, `check(PLUS|MINUS)`, `check(STAR|SLASH)` — c'est-à-dire `PREMIER` du terme suivant pour décider si l'on continue la concaténation à gauche.
- `parsePrimary()` aiguille selon `check(NUMBER) / check(STRING) / check(IDENTIFIER) / check(LPAREN)` — PREMIER de chaque alternative de primaire.

### SUIVANT (FOLLOW) : **non, pas explicitement.**
Le parseur ne calcule ni n'exploite d'ensembles SUIVANT. Les productions se terminent grâce à des **marqueurs syntaxiques explicites**, pas grâce à FOLLOW :
- Une liste de colonnes se termine quand `match(COMMA)` renvoie `false` (`parseSelect`, ligne 73).
- Un bloc se termine sur `check(RBRACE) || check(END_OF_FILE)` (`parseBlock`, ligne 145).
- Le programme entier se termine sur `END_OF_FILE` (`parse`, ligne 38).
- La clause `WHERE` est optionnelle et détectée par `match(WHERE)` ; sinon elle est simplement absente.

On n'utilise pas FOLLOW pour :
- gérer des productions ε (epsilon) : il n'y en a pratiquement pas, et les cas optionnels sont traités par `match()` direct ;
- la récupération d'erreurs : en cas d'échec, `expect(...)` lève immédiatement `SyntaxError` **sans** stratégie de *panic mode* basée sur FOLLOW.

### Résumé
| Ensemble | Utilisé ? | Comment |
|----------|-----------|--------|
| PREMIER (FIRST) | ✅ Oui, implicitement | Les `switch` / `check()` au début de chaque fonction de parsing encodent PREMIER de chaque production |
| SUIVANT (FOLLOW) | ❌ Non | Les productions se terminent par des délimiteurs explicites (`}`, `,`, `EOF`) et non par FOLLOW ; pas de récupération d'erreurs basée sur FOLLOW |

---

## 5. Conclusion

- Le projet est un **interpréteur classique à 4 phases** : lexer → parser → (chargement) → évaluateur sémantique + exécuteur.
- L'analyse syntaxique est **descendante**, implémentée par un **parseur à descente récursive LL(1)** écrit à la main.
- Les ensembles **PREMIER sont utilisés** (codés en dur dans les tests de tokens) pour choisir la production à appliquer.
- Les ensembles **SUIVANT ne sont pas utilisés** ; la fin de chaque construction est détectée par des délimiteurs lexicaux explicites.
