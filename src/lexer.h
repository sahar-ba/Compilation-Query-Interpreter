#pragma once
#include "token.h"
#include <vector>
#include <string>
#include <stdexcept>

class LexicalError : public std::runtime_error {
public:
    int line;
    LexicalError(const std::string& msg, int line)
        : std::runtime_error(msg), line(line) {}
};

class Lexer {
public:
    explicit Lexer(const std::string& source);
    std::vector<Token> tokenize();

private:
    std::string source;
    size_t pos;
    int line;

    char current() const;
    char peek(int offset = 1) const;
    void advance();
    void skipWhitespaceAndComments();
    Token readIdentifierOrKeyword();
    Token readNumber();
    Token readString();
    Token readOperator();
};
