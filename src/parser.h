#pragma once
#include "token.h"
#include "ast.h"
#include <vector>
#include <stdexcept>

class SyntaxError : public std::runtime_error {
public:
    int line;
    SyntaxError(const std::string& msg, int line)
        : std::runtime_error(msg), line(line) {}
};

class Parser {
public:
    explicit Parser(std::vector<Token> tokens);
    Program parse();

private:
    std::vector<Token> tokens;
    size_t pos;

    Token& current();
    Token& peek(int offset = 1);
    Token consume();
    Token expect(TokenType type, const std::string& context);
    bool check(TokenType type) const;
    bool match(TokenType type);

    std::shared_ptr<Stmt> parseStatement();
    std::shared_ptr<SelectStmt> parseSelect();
    std::shared_ptr<LetStmt>    parseLet();
    std::shared_ptr<IfStmt>     parseIf();
    std::shared_ptr<ForStmt>    parseFor();
    std::shared_ptr<RepeatStmt> parseRepeat();
    std::shared_ptr<PrintStmt>  parsePrint();

    std::vector<std::shared_ptr<Stmt>> parseBlock();

    // Expression parsing (Pratt / recursive descent)
    std::shared_ptr<Expr> parseExpr();
    std::shared_ptr<Expr> parseOrExpr();
    std::shared_ptr<Expr> parseAndExpr();
    std::shared_ptr<Expr> parseNotExpr();
    std::shared_ptr<Expr> parseComparison();
    std::shared_ptr<Expr> parseAddSub();
    std::shared_ptr<Expr> parseMulDiv();
    std::shared_ptr<Expr> parseUnary();
    std::shared_ptr<Expr> parsePrimary();
};
