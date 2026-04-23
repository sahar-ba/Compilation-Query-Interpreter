#pragma once
#include "ast.h"
#include <string>
#include <iosfwd>

class ASTPrinter {
public:
    explicit ASTPrinter(std::ostream& out);

    void print(const Program& program);

private:
    std::ostream& out;

    void printStmt(const std::shared_ptr<Stmt>& stmt,
                   const std::string& prefix, bool isLast);
    void printExpr(const std::shared_ptr<Expr>& expr,
                   const std::string& prefix, bool isLast,
                   const std::string& label = "");
    void printBlock(const std::vector<std::shared_ptr<Stmt>>& stmts,
                    const std::string& prefix, bool isLast,
                    const std::string& label);

    void writeBranch(const std::string& prefix, bool isLast,
                     const std::string& text);
    std::string childPrefix(const std::string& prefix, bool isLast) const;
};
