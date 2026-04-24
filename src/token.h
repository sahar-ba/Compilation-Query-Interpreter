#pragma once
#include <string>

enum class TokenType {
    // Keywords
    SELECT, FROM, WHERE, LET, IF, FOR, IN, REPEAT, PRINT, AND, OR, NOT,
    // Literals
    IDENTIFIER, NUMBER, STRING,
    // Operators
    EQ, NEQ, LT, GT, LEQ, GEQ, PLUS, MINUS, STAR, SLASH,
    // Punctuation
    COMMA, LPAREN, RPAREN, LBRACE, RBRACE, ASSIGN, DOT,
    // Special
    END_OF_FILE, UNKNOWN
};

struct Token {
    TokenType type;
    std::string value;
    int line;

    Token(TokenType t, std::string v, int l)
        : type(t), value(std::move(v)), line(l) {}
};

std::string tokenTypeName(TokenType t);
