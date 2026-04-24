#include "token.h"

std::string tokenTypeName(TokenType t) {
    switch (t) {
        case TokenType::SELECT: return "SELECT";
        case TokenType::FROM:   return "FROM";
        case TokenType::WHERE:  return "WHERE";
        case TokenType::LET:    return "LET";
        case TokenType::IF:     return "IF";
        case TokenType::FOR:    return "FOR";
        case TokenType::IN:     return "IN";
        case TokenType::REPEAT: return "REPEAT";
        case TokenType::PRINT:  return "PRINT";
        case TokenType::AND:    return "AND";
        case TokenType::OR:     return "OR";
        case TokenType::NOT:    return "NOT";
        case TokenType::IDENTIFIER: return "IDENTIFIER";
        case TokenType::NUMBER:     return "NUMBER";
        case TokenType::STRING:     return "STRING";
        case TokenType::EQ:    return "==";
        case TokenType::NEQ:   return "!=";
        case TokenType::LT:    return "<";
        case TokenType::GT:    return ">";
        case TokenType::LEQ:   return "<=";
        case TokenType::GEQ:   return ">=";
        case TokenType::PLUS:  return "+";
        case TokenType::MINUS: return "-";
        case TokenType::STAR:  return "*";
        case TokenType::SLASH: return "/";
        case TokenType::COMMA:  return ",";
        case TokenType::LPAREN: return "(";
        case TokenType::RPAREN: return ")";
        case TokenType::LBRACE: return "{";
        case TokenType::RBRACE: return "}";
        case TokenType::ASSIGN: return "=";
        case TokenType::DOT:    return ".";
        case TokenType::END_OF_FILE: return "EOF";
        default: return "UNKNOWN";
    }
}
