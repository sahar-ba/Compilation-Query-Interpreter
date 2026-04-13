#pragma once
#include "ast.h"
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <variant>
#include <stdexcept>

// ─── Value type ──────────────────────────────────────────────────────────────

using Value = std::variant<double, std::string>;

inline bool valueIsNum(const Value& v)  { return std::holds_alternative<double>(v); }
inline bool valueIsStr(const Value& v)  { return std::holds_alternative<std::string>(v); }
inline double asNum(const Value& v)     { return std::get<double>(v); }
inline const std::string& asStr(const Value& v) { return std::get<std::string>(v); }

std::string valueToString(const Value& v);
bool valueToBool(const Value& v);

// ─── Semantic Error ───────────────────────────────────────────────────────────

class SemanticError : public std::runtime_error {
public:
    SemanticError(const std::string& msg) : std::runtime_error(msg) {}
};

// ─── Table (in-memory CSV data) ───────────────────────────────────────────────

struct Table {
    std::string name;
    std::vector<std::string> columns;
    std::vector<std::vector<Value>> rows;
};

// ─── Executor ─────────────────────────────────────────────────────────────────

class Executor {
public:
    bool verbose = false;   // set to true for --verbose mode

    void loadCSV(const std::string& filename, const std::string& tableName);
    void execute(const Program& program);

private:
    std::unordered_map<std::string, Table> tables;
    std::unordered_map<std::string, Value> variables;

    void execStmt(const std::shared_ptr<Stmt>& stmt);
    void execSelect(const SelectStmt& stmt);
    void execLet(const LetStmt& stmt);
    void execIf(const IfStmt& stmt);
    void execFor(const ForStmt& stmt);
    void execRepeat(const RepeatStmt& stmt);
    void execPrint(const PrintStmt& stmt);

    Value evalExpr(const std::shared_ptr<Expr>& expr,
                   const std::unordered_map<std::string, Value>& row = {});

    Value resolveIdentifier(const std::string& name,
                            const std::unordered_map<std::string, Value>& row);

    // Verbose helpers
    void vlog(const std::string& tag, const std::string& msg) const;
    std::string exprToStr(const std::shared_ptr<Expr>& expr) const;
};
