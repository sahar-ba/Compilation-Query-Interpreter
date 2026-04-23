#include "parser.h"
#include <stdexcept>

Parser::Parser(std::vector<Token> toks) : tokens(std::move(toks)), pos(0) {}

Token& Parser::current() { return tokens[pos]; }
Token& Parser::peek(int offset) {
    size_t idx = pos + offset;
    if (idx >= tokens.size()) return tokens.back();
    return tokens[idx];
}

Token Parser::consume() {
    Token t = tokens[pos];
    if (pos + 1 < tokens.size()) pos++;
    return t;
}

Token Parser::expect(TokenType type, const std::string& ctx) {
    if (current().type != type) {
        throw SyntaxError(
            "Syntax error on line " + std::to_string(current().line) +
            ": expected " + tokenTypeName(type) + " " + ctx +
            ", got '" + current().value + "'",
            current().line);
    }
    return consume();
}

bool Parser::check(TokenType type) const { return tokens[pos].type == type; }
bool Parser::match(TokenType type) {
    if (check(type)) { consume(); return true; }
    return false;
}

Program Parser::parse() {
    Program prog;
    while (!check(TokenType::END_OF_FILE)) {
        prog.statements.push_back(parseStatement());
    }
    return prog;
}

std::shared_ptr<Stmt> Parser::parseStatement() {
    switch (current().type) {
        case TokenType::SELECT: return parseSelect();
        case TokenType::LET:    return parseLet();
        case TokenType::IF:     return parseIf();
        case TokenType::FOR:    return parseFor();
        case TokenType::REPEAT: return parseRepeat();
        case TokenType::PRINT:  return parsePrint();
        default:
            throw SyntaxError(
                "Syntax error on line " + std::to_string(current().line) +
                ": unexpected token '" + current().value + "'",
                current().line);
    }
}

std::shared_ptr<SelectStmt> Parser::
parseSelect() {
    expect(TokenType::SELECT, "at start of query");
    auto stmt = std::make_shared<SelectStmt>();

    // Parse column list: * or expr [, expr]*
    if (check(TokenType::STAR)) {
        consume();
        // empty columns = SELECT *
    } else {
        do {
            SelectColumnExpr col;
            col.expr = parseExpr();
            stmt->columns.push_back(std::move(col));
        } while (match(TokenType::COMMA));
    }

    expect(TokenType::FROM, "after column list");
    stmt->table = expect(TokenType::IDENTIFIER, "as table name").value;

    if (match(TokenType::WHERE)) {
        stmt->whereClause = parseExpr();
    }

    return stmt;
}

std::shared_ptr<LetStmt> Parser::parseLet() {
    expect(TokenType::LET, "");
    std::string name = expect(TokenType::IDENTIFIER, "as variable name").value;
    expect(TokenType::ASSIGN, "after variable name in LET");
    auto val = parseExpr();
    auto stmt = std::make_shared<LetStmt>();
    stmt->name = name;
    stmt->value = std::move(val);
    return stmt;
}

std::shared_ptr<IfStmt> Parser::parseIf() {
    expect(TokenType::IF, "");
    auto cond = parseExpr();
    auto body = parseBlock();
    auto stmt = std::make_shared<IfStmt>();
    stmt->condition = std::move(cond);
    stmt->body = std::move(body);
    return stmt;
}

std::shared_ptr<ForStmt> Parser::parseFor() {
    expect(TokenType::FOR, "");
    std::string var = expect(TokenType::IDENTIFIER, "as loop variable").value;
    expect(TokenType::IN, "after loop variable");
    std::string table = expect(TokenType::IDENTIFIER, "as table name").value;
    auto body = parseBlock();
    auto stmt = std::make_shared<ForStmt>();
    stmt->variable = var;
    stmt->table = table;
    stmt->body = std::move(body);
    return stmt;
}

std::shared_ptr<RepeatStmt> Parser::parseRepeat() {
    expect(TokenType::REPEAT, "");
    std::string numStr = expect(TokenType::NUMBER, "after REPEAT").value;
    int n = static_cast<int>(std::stod(numStr));
    if (n < 0) {
        throw SyntaxError("Syntax error: REPEAT count must be non-negative", current().line);
    }
    auto body = parseBlock();
    auto stmt = std::make_shared<RepeatStmt>();
    stmt->count = n;
    stmt->body = std::move(body);
    return stmt;
}

std::shared_ptr<PrintStmt> Parser::parsePrint() {
    expect(TokenType::PRINT, "");
    auto val = parseExpr();
    auto stmt = std::make_shared<PrintStmt>();
    stmt->value = std::move(val);
    return stmt;
}

std::vector<std::shared_ptr<Stmt>> Parser::parseBlock() {
    expect(TokenType::LBRACE, "to open block");
    std::vector<std::shared_ptr<Stmt>> stmts;
    while (!check(TokenType::RBRACE) && !check(TokenType::END_OF_FILE)) {
        stmts.push_back(parseStatement());
    }
    expect(TokenType::RBRACE, "to close block");
    return stmts;
}

// ─── Expression Parsing ──────────────────────────────────────────────────────

std::shared_ptr<Expr> Parser::parseExpr()       { return parseOrExpr(); }
std::shared_ptr<Expr> Parser::parseOrExpr() {
    auto left = parseAndExpr();
    while (check(TokenType::OR)) {
        consume();
        auto right = parseAndExpr();
        left = std::make_shared<BinaryExpr>("OR", left, right);
    }
    return left;
}

std::shared_ptr<Expr> Parser::parseAndExpr() {
    auto left = parseNotExpr();
    while (check(TokenType::AND)) {
        consume();
        auto right = parseNotExpr();
        left = std::make_shared<BinaryExpr>("AND", left, right);
    }
    return left;
}

std::shared_ptr<Expr> Parser::parseNotExpr() {
    if (check(TokenType::NOT)) {
        consume();
        auto operand = parseComparison();
        return std::make_shared<UnaryExpr>("NOT", operand);
    }
    return parseComparison();
}

std::shared_ptr<Expr> Parser::parseComparison() {
    auto left = parseAddSub();
    static const std::vector<TokenType> CMP = {
        TokenType::LT, TokenType::GT, TokenType::LEQ, TokenType::GEQ,
        TokenType::EQ, TokenType::NEQ
    };
    for (auto tt : CMP) {
        if (check(tt)) {
            std::string op = consume().value;
            auto right = parseAddSub();
            return std::make_shared<BinaryExpr>(op, left, right);
        }
    }
    return left;
}

std::shared_ptr<Expr> Parser::parseAddSub() {
    auto left = parseMulDiv();
    while (check(TokenType::PLUS) || check(TokenType::MINUS)) {
        std::string op = consume().value;
        auto right = parseMulDiv();
        left = std::make_shared<BinaryExpr>(op, left, right);
    }
    return left;
}

std::shared_ptr<Expr> Parser::parseMulDiv() {
    auto left = parseUnary();
    while (check(TokenType::STAR) || check(TokenType::SLASH)) {
        std::string op = consume().value;
        auto right = parseUnary();
        left = std::make_shared<BinaryExpr>(op, left, right);
    }
    return left;
}

std::shared_ptr<Expr> Parser::parseUnary() {
    if (check(TokenType::MINUS)) {
        consume();
        return std::make_shared<UnaryExpr>("-", parsePrimary());
    }
    return parsePrimary();
}

std::shared_ptr<Expr> Parser::parsePrimary() {
    if (check(TokenType::NUMBER)) {
        double v = std::stod(current().value);
        consume();
        return std::make_shared<NumberExpr>(v);
    }
    if (check(TokenType::STRING)) {
        std::string s = current().value;
        consume();
        return std::make_shared<StringExpr>(s);
    }
    if (check(TokenType::IDENTIFIER)) {
        std::string name = consume().value;
        // field access: name.field
        if (check(TokenType::DOT)) {
            consume();
            std::string field = expect(TokenType::IDENTIFIER, "after '.'").value;
            return std::make_shared<FieldAccessExpr>(name, field);
        }
        return std::make_shared<IdentifierExpr>(name);
    }
    if (check(TokenType::LPAREN)) {
        consume();
        auto inner = parseExpr();
        expect(TokenType::RPAREN, "closing expression");
        return inner;
    }
    throw SyntaxError(
        "Syntax error on line " + std::to_string(current().line) +
        ": unexpected token '" + current().value + "' in expression",
        current().line);
}
