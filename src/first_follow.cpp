#include "first_follow.h"
#include <algorithm>
#include <iomanip>

static const std::string EPS = "\xCE\xB5";   // "ε" (UTF-8)
static const std::string END = "$";

bool Grammar::isNonTerminal(const std::string& s) const {
    return nonTerminals.count(s) > 0;
}

SymbolSet Grammar::firstOfSequence(const std::vector<std::string>& seq,
                                   const std::map<std::string, SymbolSet>& first) const {
    SymbolSet out;
    if (seq.empty() || (seq.size() == 1 && seq[0] == EPS)) {
        out.insert(EPS);
        return out;
    }
    bool allDeriveEps = true;
    for (const auto& X : seq) {
        if (X == EPS) continue;
        SymbolSet fx;
        if (isNonTerminal(X)) {
            auto it = first.find(X);
            if (it != first.end()) fx = it->second;
        } else {
            fx.insert(X);
        }
        for (const auto& s : fx)
            if (s != EPS) out.insert(s);
        if (fx.count(EPS) == 0) { allDeriveEps = false; break; }
    }
    if (allDeriveEps) out.insert(EPS);
    return out;
}

std::map<std::string, SymbolSet> Grammar::computeFirst() const {
    std::map<std::string, SymbolSet> first;
    for (const auto& nt : nonTerminals) first[nt] = {};

    bool changed = true;
    while (changed) {
        changed = false;
        for (const auto& p : productions) {
            for (const auto& alt : p.alts) {
                SymbolSet fa = firstOfSequence(alt, first);
                size_t before = first[p.lhs].size();
                first[p.lhs].insert(fa.begin(), fa.end());
                if (first[p.lhs].size() > before) changed = true;
            }
        }
    }
    return first;
}

std::map<std::string, SymbolSet> Grammar::computeFollow(
        const std::map<std::string, SymbolSet>& first) const {
    std::map<std::string, SymbolSet> follow;
    for (const auto& nt : nonTerminals) follow[nt] = {};
    follow[startSymbol].insert(END);

    bool changed = true;
    while (changed) {
        changed = false;
        for (const auto& p : productions) {
            for (const auto& alt : p.alts) {
                for (size_t i = 0; i < alt.size(); i++) {
                    const std::string& B = alt[i];
                    if (!isNonTerminal(B)) continue;
                    std::vector<std::string> beta(alt.begin() + i + 1, alt.end());
                    SymbolSet fb = firstOfSequence(beta, first);

                    size_t before = follow[B].size();
                    for (const auto& s : fb)
                        if (s != EPS) follow[B].insert(s);
                    if (fb.count(EPS) > 0) {
                        for (const auto& s : follow[p.lhs])
                            follow[B].insert(s);
                    }
                    if (follow[B].size() > before) changed = true;
                }
            }
        }
    }
    return follow;
}

// ── Grammar definition ───────────────────────────────────────────────────────
// Derived directly from src/parser.cpp, rewritten in LL(1) form:
// iteration (while-loops) becomes right-recursion with ε productions.

Grammar miniQueryGrammar() {
    Grammar g;
    g.startSymbol = "Program";

    auto add = [&](const std::string& lhs,
                   std::vector<std::vector<std::string>> alts) {
        g.productions.push_back({lhs, std::move(alts)});
        g.nonTerminals.insert(lhs);
    };

    add("Program",      { {"Statement", "Program"}, {EPS} });
    add("Statement",    { {"SelectStmt"}, {"LetStmt"}, {"IfStmt"},
                          {"ForStmt"}, {"RepeatStmt"}, {"PrintStmt"} });

    add("SelectStmt",   { {"SELECT", "SelectList", "FROM", "IDENTIFIER", "WhereOpt"} });
    add("SelectList",   { {"STAR"}, {"ExprList"} });
    add("ExprList",     { {"Expr", "ExprListRest"} });
    add("ExprListRest", { {"COMMA", "Expr", "ExprListRest"}, {EPS} });
    add("WhereOpt",     { {"WHERE", "Expr"}, {EPS} });

    add("LetStmt",      { {"LET", "IDENTIFIER", "ASSIGN", "Expr"} });
    add("IfStmt",       { {"IF", "Expr", "Block"} });
    add("ForStmt",      { {"FOR", "IDENTIFIER", "IN", "IDENTIFIER", "Block"} });
    add("RepeatStmt",   { {"REPEAT", "NUMBER", "Block"} });
    add("PrintStmt",    { {"PRINT", "Expr"} });

    add("Block",        { {"LBRACE", "StmtList", "RBRACE"} });
    add("StmtList",     { {"Statement", "StmtList"}, {EPS} });

    add("Expr",         { {"OrExpr"} });
    add("OrExpr",       { {"AndExpr", "OrExprRest"} });
    add("OrExprRest",   { {"OR", "AndExpr", "OrExprRest"}, {EPS} });
    add("AndExpr",      { {"NotExpr", "AndExprRest"} });
    add("AndExprRest",  { {"AND", "NotExpr", "AndExprRest"}, {EPS} });
    add("NotExpr",      { {"NOT", "Comparison"}, {"Comparison"} });
    add("Comparison",   { {"AddSub", "CmpOpt"} });
    add("CmpOpt",       { {"CmpOp", "AddSub"}, {EPS} });
    add("CmpOp",        { {"LT"}, {"GT"}, {"LEQ"}, {"GEQ"}, {"EQ"}, {"NEQ"} });
    add("AddSub",       { {"MulDiv", "AddSubRest"} });
    add("AddSubRest",   { {"PLUS",  "MulDiv", "AddSubRest"},
                          {"MINUS", "MulDiv", "AddSubRest"},
                          {EPS} });
    add("MulDiv",       { {"Unary", "MulDivRest"} });
    add("MulDivRest",   { {"STAR",  "Unary", "MulDivRest"},
                          {"SLASH", "Unary", "MulDivRest"},
                          {EPS} });
    add("Unary",        { {"MINUS", "Primary"}, {"Primary"} });
    add("Primary",      { {"NUMBER"}, {"STRING"},
                          {"IDENTIFIER", "IdTail"},
                          {"LPAREN", "Expr", "RPAREN"} });
    add("IdTail",       { {"DOT", "IDENTIFIER"}, {EPS} });

    return g;
}

// ── Display helpers ──────────────────────────────────────────────────────────

// ANSI colours (kept local so this module has no deps on main.cpp)
#define C_RESET "\033[0m"
#define C_BOLD  "\033[1m"
#define C_NT    "\033[38;2;99;154;171m"
#define C_T     "\033[38;2;187;205;229m"
#define C_EPS   "\033[38;2;251;54;64m"
#define C_GRAY  "\033[38;2;120;120;120m"
#define C_TITLE "\033[38;2;30;56;136m"

static std::string colourSymbol(const std::string& s, const Grammar& g) {
    if (s == EPS)                 return std::string(C_EPS) + s + C_RESET;
    if (g.isNonTerminal(s))       return std::string(C_NT)  + s + C_RESET;
    return std::string(C_T) + s + C_RESET;
}

void printGrammar(std::ostream& os, const Grammar& g) {
    size_t w = 0;
    for (const auto& p : g.productions) w = std::max(w, p.lhs.size());

    os << C_BOLD << C_TITLE << "  Grammar (LL(1) form)" << C_RESET << "\n";
    os << C_GRAY << "  " << std::string(60, '-') << C_RESET << "\n";

    for (const auto& p : g.productions) {
        os << "  " << C_NT << C_BOLD << std::left
           << std::setw((int)w) << p.lhs << C_RESET << " " << C_GRAY << "→" << C_RESET << " ";
        bool firstAlt = true;
        for (const auto& alt : p.alts) {
            if (!firstAlt) {
                os << "\n  " << std::string(w, ' ') << " " << C_GRAY << "│" << C_RESET << " ";
            }
            firstAlt = false;
            if (alt.empty()) {
                os << C_EPS << EPS << C_RESET;
            } else {
                for (size_t i = 0; i < alt.size(); i++) {
                    if (i > 0) os << " ";
                    os << colourSymbol(alt[i], g);
                }
            }
        }
        os << "\n";
    }
    os << "\n";
}

static std::string setToStr(const SymbolSet& s, const Grammar& g) {
    std::string r = "{ ";
    bool first = true;
    for (const auto& x : s) {
        if (!first) r += ", ";
        first = false;
        r += colourSymbol(x, g);
    }
    r += " }";
    return r;
}

void printFirstFollow(std::ostream& os, const Grammar& g) {
    auto first  = g.computeFirst();
    auto follow = g.computeFollow(first);

    size_t w = 0;
    for (const auto& nt : g.nonTerminals) w = std::max(w, nt.size());

    // Display non-terminals in declaration order (more readable than alphabetical)
    std::vector<std::string> order;
    std::set<std::string> seen;
    for (const auto& p : g.productions) {
        if (!seen.count(p.lhs)) { order.push_back(p.lhs); seen.insert(p.lhs); }
    }

    os << C_BOLD << C_TITLE << "  PREMIER (FIRST) sets" << C_RESET << "\n";
    os << C_GRAY << "  " << std::string(60, '-') << C_RESET << "\n";
    for (const auto& nt : order) {
        os << "  " << C_NT << std::left << std::setw((int)w) << nt << C_RESET
           << " : " << setToStr(first[nt], g) << "\n";
    }

    os << "\n" << C_BOLD << C_TITLE << "  SUIVANT (FOLLOW) sets" << C_RESET << "\n";
    os << C_GRAY << "  " << std::string(60, '-') << C_RESET << "\n";
    for (const auto& nt : order) {
        os << "  " << C_NT << std::left << std::setw((int)w) << nt << C_RESET
           << " : " << setToStr(follow[nt], g) << "\n";
    }
    os << "\n";
}
