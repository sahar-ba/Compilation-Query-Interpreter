#include "lexer.h"
#include <cctype>
#include <unordered_map>

static const std::unordered_map<std::string, TokenType> KEYWORDS = {
    {"SELECT", TokenType::SELECT},
    {"FROM",   TokenType::FROM},
    {"WHERE",  TokenType::WHERE},
    {"LET",    TokenType::LET},
    {"IF",     TokenType::IF},
    {"FOR",    TokenType::FOR},
    {"IN",     TokenType::IN},
    {"REPEAT", TokenType::REPEAT},
    {"PRINT",  TokenType::PRINT},
    {"AND",    TokenType::AND},
    {"OR",     TokenType::OR},
    {"NOT",    TokenType::NOT},
};

Lexer::Lexer(const std::string& src) : source(src), pos(0), line(1) {}

char Lexer::current() const {
    return pos < source.size() ? source[pos] : '\0';
}

char Lexer::peek(int offset) const {
    size_t p = pos + offset;
    return p < source.size() ? source[p] : '\0';
}

void Lexer::advance() {
    if (pos < source.size()) {
        if (source[pos] == '\n') line++;
        pos++;
    }
}

void Lexer::skipWhitespaceAndComments() {
    while (pos < source.size()) {
        if (std::isspace(current())) {
            advance();
        } else if (current() == '-' && peek() == '-') {
            // single-line comment: -- ...
            while (pos < source.size() && current() != '\n') advance();
        } else {
            break;
        }
    }
}

Token Lexer::readIdentifierOrKeyword() {
    std::string val;
    int startLine = line;
    while (pos < source.size() && (std::isalnum(current()) || current() == '_')) {
        val += current();
        advance();
    }
    // Convert to uppercase for keyword matching
    std::string upper = val;
    for (char& c : upper) c = std::toupper(c);
    auto it = KEYWORDS.find(upper);
    if (it != KEYWORDS.end()) {
        return Token(it->second, upper, startLine);
    }
    return Token(TokenType::IDENTIFIER, val, startLine);
}

Token Lexer::readNumber() {
    std::string val;
    int startLine = line;
    bool hasDot = false;
    while (pos < source.size() && (std::isdigit(current()) || (current() == '.' && !hasDot))) {
        if (current() == '.') hasDot = true;
        val += current();
        advance();
    }
    return Token(TokenType::NUMBER, val, startLine);
}

Token Lexer::readString() {
    std::string val;
    int startLine = line;
    advance(); // skip opening quote
    while (pos < source.size() && current() != '"') {
        if (current() == '\n') {
            throw LexicalError("Unterminated string literal", startLine);
        }
        val += current();
        advance();
    }
    if (current() != '"') {
        throw LexicalError("Unterminated string literal", startLine);
    }
    advance(); // skip closing quote
    return Token(TokenType::STRING, val, startLine);
}

Token Lexer::readOperator() {
    int startLine = line;
    char c = current();
    advance();
    char n = current();

    if (c == '<' && n == '=') { advance(); return Token(TokenType::LEQ, "<=", startLine); }
    if (c == '>' && n == '=') { advance(); return Token(TokenType::GEQ, ">=", startLine); }
    if (c == '!' && n == '=') { advance(); return Token(TokenType::NEQ, "!=", startLine); }
    if (c == '=' && n == '=') { advance(); return Token(TokenType::EQ,  "==", startLine); }

    switch (c) {
        case '<': return Token(TokenType::LT,     "<",  startLine);
        case '>': return Token(TokenType::GT,     ">",  startLine);
        case '=': return Token(TokenType::ASSIGN, "=",  startLine);
        case '+': return Token(TokenType::PLUS,   "+",  startLine);
        case '-': return Token(TokenType::MINUS,  "-",  startLine);
        case '*': return Token(TokenType::STAR,   "*",  startLine);
        case '/': return Token(TokenType::SLASH,  "/",  startLine);
        case ',': return Token(TokenType::COMMA,  ",",  startLine);
        case '(': return Token(TokenType::LPAREN, "(",  startLine);
        case ')': return Token(TokenType::RPAREN, ")",  startLine);
        case '{': return Token(TokenType::LBRACE, "{",  startLine);
        case '}': return Token(TokenType::RBRACE, "}",  startLine);
        case '.': return Token(TokenType::DOT,    ".",  startLine);
        default:
            throw LexicalError(
                std::string("Lexical error on line ") + std::to_string(startLine) +
                ": unexpected character '" + c + "'",
                startLine);
    }
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    while (true) {
        skipWhitespaceAndComments();
        if (pos >= source.size()) {
            tokens.emplace_back(TokenType::END_OF_FILE, "EOF", line);
            break;
        }
        char c = current();
        if (std::isalpha(c) || c == '_') {
            tokens.push_back(readIdentifierOrKeyword());
        } else if (std::isdigit(c)) {
            tokens.push_back(readNumber());
        } else if (c == '"') {
            tokens.push_back(readString());
        } else {
            tokens.push_back(readOperator());
        }
    }
    return tokens;
}
