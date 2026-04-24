#pragma once
#include <string>
#include <vector>
#include <memory>

// ─── Expression Nodes ───────────────────────────────────────────────────────

struct Expr {
    virtual ~Expr() = default;
    virtual std::string toString() const = 0;
};

struct NumberExpr : Expr {
    double value;
    explicit NumberExpr(double v) : value(v) {}
    std::string toString() const override { return std::to_string(value); }
};

struct StringExpr : Expr {
    std::string value;
    explicit StringExpr(std::string v) : value(std::move(v)) {}
    std::string toString() const override { return "\"" + value + "\""; }
};

struct IdentifierExpr : Expr {
    std::string name;
    explicit IdentifierExpr(std::string n) : name(std::move(n)) {}
    std::string toString() const override { return name; }
};

// e.g. table.column  or  variable
struct FieldAccessExpr : Expr {
    std::string object;
    std::string field;
    FieldAccessExpr(std::string o, std::string f)
        : object(std::move(o)), field(std::move(f)) {}
    std::string toString() const override { return object + "." + field; }
};

struct BinaryExpr : Expr {
    std::string op;
    std::shared_ptr<Expr> left;
    std::shared_ptr<Expr> right;
    BinaryExpr(std::string o, std::shared_ptr<Expr> l, std::shared_ptr<Expr> r)
        : op(std::move(o)), left(std::move(l)), right(std::move(r)) {}
    std::string toString() const override {
        return "(" + left->toString() + " " + op + " " + right->toString() + ")";
    }
};

struct UnaryExpr : Expr {
    std::string op;
    std::shared_ptr<Expr> operand;
    UnaryExpr(std::string o, std::shared_ptr<Expr> expr)
        : op(std::move(o)), operand(std::move(expr)) {}
    std::string toString() const override {
        return "(" + op + " " + operand->toString() + ")";
    }
};

// ─── Statement Nodes ────────────────────────────────────────────────────────

struct Stmt {
    virtual ~Stmt() = default;
};

// SELECT col1, col2+expr  FROM table  WHERE condition
struct SelectColumnExpr {
    std::shared_ptr<Expr> expr;
    std::string alias; // optional alias
};

struct SelectStmt : Stmt {
    std::vector<SelectColumnExpr> columns;  // empty = SELECT *
    std::string table;
    std::shared_ptr<Expr> whereClause;      // may be nullptr
};

// LET name = expr
struct LetStmt : Stmt {
    std::string name;
    std::shared_ptr<Expr> value;
};

// IF condition { body }
struct IfStmt : Stmt {
    std::shared_ptr<Expr> condition;
    std::vector<std::shared_ptr<Stmt>> body;
};

// FOR var IN table { body }
struct ForStmt : Stmt {
    std::string variable;
    std::string table;
    std::vector<std::shared_ptr<Stmt>> body;
};

// REPEAT n { body }
struct RepeatStmt : Stmt {
    int count;
    std::vector<std::shared_ptr<Stmt>> body;
};

// PRINT expr
struct PrintStmt : Stmt {
    std::shared_ptr<Expr> value;
};

// ─── Program ─────────────────────────────────────────────────────────────────

struct Program {
    std::vector<std::shared_ptr<Stmt>> statements;
};
