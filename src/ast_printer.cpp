#include "ast_printer.h"
#include <ostream>
#include <cmath>
#include <sstream>
#include <iomanip>

#define CLR_RESET   "\033[0m"
#define CLR_BOLD    "\033[1m"
#define CLR_GRAY    "\033[38;2;99;154;171m"
#define CLR_CYAN    "\033[38;2;99;154;171m"
#define CLR_YELLOW  "\033[38;2;187;205;229m"
#define CLR_GREEN   "\033[38;2;30;56;136m"

ASTPrinter::ASTPrinter(std::ostream& o) : out(o) {}

static std::string numToStr(double d) {
    if (d == std::floor(d) && std::abs(d) < 1e15)
        return std::to_string(static_cast<long long>(d));
    std::ostringstream ss;
    ss << std::setprecision(6) << d;
    return ss.str();
}

std::string ASTPrinter::childPrefix(const std::string& prefix, bool isLast) const {
    return prefix + (isLast ? "    " : "│   ");
}

void ASTPrinter::writeBranch(const std::string& prefix, bool isLast,
                             const std::string& text) {
    out << CLR_GRAY << prefix << (isLast ? "└── " : "├── ") << CLR_RESET
        << text << "\n";
}

void ASTPrinter::print(const Program& program) {
    out << CLR_BOLD << CLR_CYAN << "Program" << CLR_RESET
        << CLR_GRAY << "  (" << program.statements.size() << " statement(s))"
        << CLR_RESET << "\n";
    for (size_t i = 0; i < program.statements.size(); i++) {
        bool last = (i + 1 == program.statements.size());
        printStmt(program.statements[i], "", last);
    }
}

void ASTPrinter::printBlock(const std::vector<std::shared_ptr<Stmt>>& stmts,
                            const std::string& prefix, bool isLast,
                            const std::string& label) {
    writeBranch(prefix, isLast,
                std::string(CLR_GRAY) + label + " [" +
                std::to_string(stmts.size()) + "]" + CLR_RESET);
    std::string cp = childPrefix(prefix, isLast);
    for (size_t i = 0; i < stmts.size(); i++) {
        bool last = (i + 1 == stmts.size());
        printStmt(stmts[i], cp, last);
    }
}

void ASTPrinter::printStmt(const std::shared_ptr<Stmt>& stmt,
                           const std::string& prefix, bool isLast) {
    if (auto* s = dynamic_cast<SelectStmt*>(stmt.get())) {
        writeBranch(prefix, isLast,
                    std::string(CLR_BOLD) + CLR_CYAN + "SelectStmt" + CLR_RESET);
        std::string cp = childPrefix(prefix, isLast);

        // columns
        if (s->columns.empty()) {
            writeBranch(cp, false,
                        std::string(CLR_YELLOW) + "columns: *" + CLR_RESET);
        } else {
            writeBranch(cp, false,
                        std::string(CLR_YELLOW) + "columns [" +
                        std::to_string(s->columns.size()) + "]" + CLR_RESET);
            std::string ccp = childPrefix(cp, false);
            for (size_t i = 0; i < s->columns.size(); i++) {
                bool last = (i + 1 == s->columns.size());
                printExpr(s->columns[i].expr, ccp, last, "col");
            }
        }

        // table
        bool lastTable = (s->whereClause == nullptr);
        writeBranch(cp, lastTable,
                    std::string(CLR_YELLOW) + "table: " + CLR_RESET + s->table);

        // where
        if (s->whereClause) {
            writeBranch(cp, true,
                        std::string(CLR_YELLOW) + "where" + CLR_RESET);
            std::string wcp = childPrefix(cp, true);
            printExpr(s->whereClause, wcp, true);
        }
        return;
    }

    if (auto* s = dynamic_cast<LetStmt*>(stmt.get())) {
        writeBranch(prefix, isLast,
                    std::string(CLR_BOLD) + CLR_CYAN + "LetStmt" + CLR_RESET +
                    "  " + CLR_YELLOW + "name: " + CLR_RESET + s->name);
        std::string cp = childPrefix(prefix, isLast);
        printExpr(s->value, cp, true, "value");
        return;
    }

    if (auto* s = dynamic_cast<IfStmt*>(stmt.get())) {
        writeBranch(prefix, isLast,
                    std::string(CLR_BOLD) + CLR_CYAN + "IfStmt" + CLR_RESET);
        std::string cp = childPrefix(prefix, isLast);
        printExpr(s->condition, cp, false, "condition");
        printBlock(s->body, cp, true, "body");
        return;
    }

    if (auto* s = dynamic_cast<ForStmt*>(stmt.get())) {
        writeBranch(prefix, isLast,
                    std::string(CLR_BOLD) + CLR_CYAN + "ForStmt" + CLR_RESET +
                    "  " + CLR_YELLOW + "var: " + CLR_RESET + s->variable +
                    "  " + CLR_YELLOW + "table: " + CLR_RESET + s->table);
        std::string cp = childPrefix(prefix, isLast);
        printBlock(s->body, cp, true, "body");
        return;
    }

    if (auto* s = dynamic_cast<RepeatStmt*>(stmt.get())) {
        writeBranch(prefix, isLast,
                    std::string(CLR_BOLD) + CLR_CYAN + "RepeatStmt" + CLR_RESET +
                    "  " + CLR_YELLOW + "count: " + CLR_RESET +
                    std::to_string(s->count));
        std::string cp = childPrefix(prefix, isLast);
        printBlock(s->body, cp, true, "body");
        return;
    }

    if (auto* s = dynamic_cast<PrintStmt*>(stmt.get())) {
        writeBranch(prefix, isLast,
                    std::string(CLR_BOLD) + CLR_CYAN + "PrintStmt" + CLR_RESET);
        std::string cp = childPrefix(prefix, isLast);
        printExpr(s->value, cp, true, "value");
        return;
    }

    writeBranch(prefix, isLast, "<UnknownStmt>");
}

void ASTPrinter::printExpr(const std::shared_ptr<Expr>& expr,
                           const std::string& prefix, bool isLast,
                           const std::string& label) {
    std::string lbl = label.empty() ? "" :
                      std::string(CLR_YELLOW) + label + ": " + CLR_RESET;

    if (!expr) {
        writeBranch(prefix, isLast, lbl + "(null)");
        return;
    }

    if (auto* n = dynamic_cast<NumberExpr*>(expr.get())) {
        writeBranch(prefix, isLast, lbl +
                    std::string(CLR_GREEN) + "NumberExpr " + CLR_RESET +
                    numToStr(n->value));
        return;
    }
    if (auto* s = dynamic_cast<StringExpr*>(expr.get())) {
        writeBranch(prefix, isLast, lbl +
                    std::string(CLR_GREEN) + "StringExpr " + CLR_RESET +
                    "\"" + s->value + "\"");
        return;
    }
    if (auto* id = dynamic_cast<IdentifierExpr*>(expr.get())) {
        writeBranch(prefix, isLast, lbl +
                    std::string(CLR_GREEN) + "IdentifierExpr " + CLR_RESET +
                    id->name);
        return;
    }
    if (auto* fa = dynamic_cast<FieldAccessExpr*>(expr.get())) {
        writeBranch(prefix, isLast, lbl +
                    std::string(CLR_GREEN) + "FieldAccessExpr " + CLR_RESET +
                    fa->object + "." + fa->field);
        return;
    }
    if (auto* u = dynamic_cast<UnaryExpr*>(expr.get())) {
        writeBranch(prefix, isLast, lbl +
                    std::string(CLR_GREEN) + "UnaryExpr " + CLR_RESET +
                    "'" + u->op + "'");
        std::string cp = childPrefix(prefix, isLast);
        printExpr(u->operand, cp, true, "operand");
        return;
    }
    if (auto* b = dynamic_cast<BinaryExpr*>(expr.get())) {
        writeBranch(prefix, isLast, lbl +
                    std::string(CLR_GREEN) + "BinaryExpr " + CLR_RESET +
                    "'" + b->op + "'");
        std::string cp = childPrefix(prefix, isLast);
        printExpr(b->left,  cp, false, "left");
        printExpr(b->right, cp, true,  "right");
        return;
    }

    writeBranch(prefix, isLast, lbl + "<UnknownExpr>");
}
