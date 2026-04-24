#pragma once
#include "ast.h"
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <stdexcept>

// ─── Value type (C++14 compatible) ────────────────────────────────────────────

class Value {
public:
    enum Type { NUM, STR };
    
    Value() : type(NUM), num_val(0.0) {}
    Value(double d) : type(NUM), num_val(d) {}
    Value(const std::string& s) : type(STR), str_val(s) {}
    Value(const char* s) : type(STR), str_val(s) {}
    
    Type getType() const { return type; }
    bool isNum() const { return type == NUM; }
    bool isStr() const { return type == STR; }
    double asNum() const { return num_val; }
    const std::string& asStr() const { return str_val; }
    
private:
    Type type;
    double num_val;
    std::string str_val;
};

inline bool valueIsNum(const Value& v)  { return v.isNum(); }
inline bool valueIsStr(const Value& v)  { return v.isStr(); }
inline double asNum(const Value& v)     { return v.asNum(); }
inline const std::string& asStr(const Value& v) { return v.asStr(); }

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
