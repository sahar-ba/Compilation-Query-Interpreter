#pragma once
#include <string>
#include <vector>
#include <set>
#include <map>
#include <ostream>

// A symbol is a std::string:
//   - a non-terminal (CamelCase, e.g. "Expr")
//   - a terminal (upper-case TokenType name, e.g. "SELECT", "IDENTIFIER")
//   - the empty word "ε"
//   - the end-of-input marker "$"
using SymbolSet = std::set<std::string>;

struct Production {
    std::string lhs;
    std::vector<std::vector<std::string>> alts;  // list of right-hand-side alternatives
};

struct Grammar {
    std::vector<Production> productions;   // in declaration order
    std::set<std::string>   nonTerminals;
    std::string             startSymbol;

    bool isNonTerminal(const std::string& s) const;

    // FIRST of a sequence of symbols (handles ε propagation).
    SymbolSet firstOfSequence(const std::vector<std::string>& seq,
                              const std::map<std::string, SymbolSet>& first) const;

    // Fixed-point computation of FIRST / FOLLOW sets.
    std::map<std::string, SymbolSet> computeFirst() const;
    std::map<std::string, SymbolSet> computeFollow(
        const std::map<std::string, SymbolSet>& first) const;
};

// Returns the MiniQuery grammar in LL(1) form
// (iteration rewritten as right-recursive productions with ε).
Grammar miniQueryGrammar();

void printGrammar(std::ostream& os, const Grammar& g);
void printFirstFollow(std::ostream& os, const Grammar& g);
