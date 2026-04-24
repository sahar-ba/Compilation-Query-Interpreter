#include "executor.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <algorithm>

// ─── ANSI colours (used only when verbose) ───────────────────────────────────

#define CLR_RESET "\033[0m"
#define CLR_BOLD "\033[1m"
#define CLR_CYAN "\033[38;2;99;154;171m"    // #639fab - Steel Blue
#define CLR_YELLOW "\033[38;2;187;205;229m" // #bbcde5 - Light Blue
#define CLR_GREEN "\033[38;2;30;56;136m"    // #1e3888 - Navy Blue
#define CLR_BLUE "\033[38;2;255;255;255m"   // #ffffff - White
#define CLR_MAGENTA "\033[38;2;146;20;12m"  // #92140c - Dark Red
#define CLR_RED "\033[38;2;146;20;12m"      // #92140c - Dark Red
#define CLR_GRAY "\033[38;2;99;154;171m"    // #639fab - Steel Blue

// ─── Verbose logger ───────────────────────────────────────────────────────────

void Executor::vlog(const std::string& tag, const std::string& msg) const {
    if (!verbose) return;
    // Colour-code by tag category
    std::string colour = CLR_GRAY;
         if (tag == "SEMANTIC") colour = CLR_CYAN;
    else if (tag == "EXEC")   colour = CLR_GREEN;
    else if (tag == "EXPR")   colour = CLR_YELLOW;
    else if (tag == "FILTER") colour = CLR_MAGENTA;
    else if (tag == "ROW")    colour = CLR_BLUE;
    else if (tag == "VAR")    colour = CLR_GREEN;
    std::string tag2 = "";
    if (tag == "SEMANTIC")
        tag2 = "SEMANTIC";
    else if (tag == "EXEC")   tag2 = "EXEC    ";
    else if (tag == "EXPR")   tag2 = "EXPR    ";
    else if (tag == "FILTER") tag2 = "FILTER  ";
    else if (tag == "ROW")    tag2 = "ROW     ";
    else if (tag == "VAR")    tag2 = "VAR     ";
    std::cerr << colour << CLR_BOLD << "[" << tag2 << "] " << CLR_RESET
              << colour << msg << CLR_RESET << "\n";
}

// ─── Expression pretty-printer (for verbose display) ─────────────────────────

std::string Executor::exprToStr(const std::shared_ptr<Expr>& expr) const {
    if (!expr) return "(null)";
    if (auto* n = dynamic_cast<NumberExpr*>(expr.get())) {
        double d = n->value;
        if (d == std::floor(d)) return std::to_string((long long)d);
        return std::to_string(d);
    }
    if (auto* s = dynamic_cast<StringExpr*>(expr.get()))
        return "\"" + s->value + "\"";
    if (auto* id = dynamic_cast<IdentifierExpr*>(expr.get()))
        return id->name;
    if (auto* fa = dynamic_cast<FieldAccessExpr*>(expr.get()))
        return fa->object + "." + fa->field;
    if (auto* b = dynamic_cast<BinaryExpr*>(expr.get()))
        return exprToStr(b->left) + " " + b->op + " " + exprToStr(b->right);
    if (auto* u = dynamic_cast<UnaryExpr*>(expr.get()))
        return u->op + " " + exprToStr(u->operand);
    return "?";
}

// ─── Value helpers ────────────────────────────────────────────────────────────

std::string valueToString(const Value& v) {
    if (valueIsNum(v)) {
        double d = asNum(v);
        if (d == std::floor(d) && std::abs(d) < 1e15)
            return std::to_string(static_cast<long long>(d));
        std::ostringstream ss;
        ss << std::setprecision(6) << d;
        return ss.str();
    }
    return asStr(v);
}

bool valueToBool(const Value& v) {
    if (valueIsNum(v)) return asNum(v) != 0.0;
    return !asStr(v).empty();
}

// ─── CSV Loading ──────────────────────────────────────────────────────────────

void Executor::loadCSV(const std::string& filename, const std::string& tableName) {
    std::ifstream file(filename);
    if (!file.is_open())
        throw SemanticError("Semantic error: cannot open file '" + filename + "'");

    Table table;
    table.name = tableName;
    std::string line;
    bool firstLine = true;

    while (std::getline(file, line)) {
        if (line.empty()) continue;
        std::vector<std::string> fields;
        std::istringstream ss(line);
        std::string field;
        while (std::getline(ss, field, ',')) {
            while (!field.empty() && std::isspace((unsigned char)field.front())) field.erase(field.begin());
            while (!field.empty() && std::isspace((unsigned char)field.back()))  field.pop_back();
            fields.push_back(field);
        }
        if (firstLine) {
            table.columns = fields;
            firstLine = false;
        } else {
            std::vector<Value> row;
            for (const auto& f : fields) {
                try {
                    size_t idx;
                    double d = std::stod(f, &idx);
                    if (idx == f.size()) { row.push_back(d); continue; }
                } catch (...) {}
                row.push_back(f);
            }
            while (row.size() < table.columns.size())
                row.push_back(std::string(""));
            table.rows.push_back(row);
        }
    }

    vlog("SEMANTIC", "Table '" + tableName + "' loaded — " +
         std::to_string(table.columns.size()) + " columns, " +
         std::to_string(table.rows.size()) + " rows");

    if (verbose) {
        std::string cols = "  Columns: ";
        for (size_t i = 0; i < table.columns.size(); i++) {
            cols += table.columns[i];
            if (i + 1 < table.columns.size()) cols += ", ";
        }
        vlog("SEMANTIC", cols);
    }

    tables[tableName] = std::move(table);
}

// ─── Identifier Resolution ────────────────────────────────────────────────────

Value Executor::resolveIdentifier(const std::string& name,
                                  const std::unordered_map<std::string, Value>& row) {
    auto it = row.find(name);
    if (it != row.end()) {
        vlog("EXPR", "  Identifier '" + name + "' → column value = " + valueToString(it->second));
        return it->second;
    }
    auto vit = variables.find(name);
    if (vit != variables.end()) {
        vlog("EXPR", "  Identifier '" + name + "' → variable value = " + valueToString(vit->second));
        return vit->second;
    }
    throw SemanticError("Semantic error: undefined variable or column '" + name + "'");
}

// ─── Expression Evaluator ─────────────────────────────────────────────────────

Value Executor::evalExpr(const std::shared_ptr<Expr>& expr,
                         const std::unordered_map<std::string, Value>& row) {
    if (auto* n = dynamic_cast<NumberExpr*>(expr.get()))
        return n->value;

    if (auto* s = dynamic_cast<StringExpr*>(expr.get()))
        return s->value;

    if (auto* id = dynamic_cast<IdentifierExpr*>(expr.get()))
        return resolveIdentifier(id->name, row);

    if (auto* fa = dynamic_cast<FieldAccessExpr*>(expr.get())) {
        auto it = row.find(fa->field);
        if (it != row.end()) return it->second;
        std::string key = fa->object + "." + fa->field;
        auto it2 = row.find(key);
        if (it2 != row.end()) return it2->second;
        throw SemanticError("Semantic error: field '" + fa->field + "' not found");
    }

    if (auto* u = dynamic_cast<UnaryExpr*>(expr.get())) {
        Value v = evalExpr(u->operand, row);
        if (u->op == "-") {
            if (!valueIsNum(v))
                throw SemanticError("Semantic error: unary '-' requires a number");
            return -asNum(v);
        }
        if (u->op == "NOT")
            return valueToBool(v) ? 0.0 : 1.0;
    }

    if (auto* b = dynamic_cast<BinaryExpr*>(expr.get())) {
        if (b->op == "AND") {
            Value lv = evalExpr(b->left, row);
            if (!valueToBool(lv)) { vlog("EXPR", "  AND short-circuit → false"); return 0.0; }
            return valueToBool(evalExpr(b->right, row)) ? 1.0 : 0.0;
        }
        if (b->op == "OR") {
            Value lv = evalExpr(b->left, row);
            if (valueToBool(lv)) { vlog("EXPR", "  OR short-circuit → true"); return 1.0; }
            return valueToBool(evalExpr(b->right, row)) ? 1.0 : 0.0;
        }

        Value lv = evalExpr(b->left,  row);
        Value rv = evalExpr(b->right, row);

        auto requireNums = [&](const std::string& op) {
            if (!valueIsNum(lv) || !valueIsNum(rv))
                throw SemanticError("Semantic error: operator '" + op + "' requires numbers");
        };

        Value result = 0.0;
        if (b->op == "+") {
            result = (valueIsStr(lv) || valueIsStr(rv))
                ? Value(valueToString(lv) + valueToString(rv))
                : Value(asNum(lv) + asNum(rv));
        } else if (b->op == "-") { requireNums("-"); result = asNum(lv) - asNum(rv); }
        else if (b->op == "*")   { requireNums("*"); result = asNum(lv) * asNum(rv); }
        else if (b->op == "/")   {
            requireNums("/");
            if (asNum(rv) == 0) throw SemanticError("Semantic error: division by zero");
            result = asNum(lv) / asNum(rv);
        } else {
            auto cmpNum = [&]() -> int {
                if (valueIsNum(lv) && valueIsNum(rv))
                    return (asNum(lv) < asNum(rv)) ? -1 : (asNum(lv) > asNum(rv)) ? 1 : 0;
                return valueToString(lv).compare(valueToString(rv));
            };
            if      (b->op == "<")  result = cmpNum() < 0  ? 1.0 : 0.0;
            else if (b->op == ">")  result = cmpNum() > 0  ? 1.0 : 0.0;
            else if (b->op == "<=") result = cmpNum() <= 0 ? 1.0 : 0.0;
            else if (b->op == ">=") result = cmpNum() >= 0 ? 1.0 : 0.0;
            else if (b->op == "==") result = cmpNum() == 0 ? 1.0 : 0.0;
            else if (b->op == "!=") result = cmpNum() != 0 ? 1.0 : 0.0;
        }

        vlog("EXPR", "  Eval: " + valueToString(lv) + " " + b->op +
             " " + valueToString(rv) + " = " + valueToString(result));
        return result;
    }

    throw SemanticError("Semantic error: unknown expression type");
}

// ─── Statement Execution ─────────────────────────────────────────────────────

void Executor::execute(const Program& prog) {
    vlog("EXEC", "Starting execution — " +
         std::to_string(prog.statements.size()) + " top-level statement(s)");
    int idx = 0;
    for (auto& stmt : prog.statements) {
        vlog("EXEC", "--- Statement #" + std::to_string(++idx) + " ---");
        execStmt(stmt);
    }
    vlog("EXEC", "Execution complete");
}

void Executor::execStmt(const std::shared_ptr<Stmt>& stmt) {
    if (auto* s = dynamic_cast<SelectStmt*>(stmt.get())) return execSelect(*s);
    if (auto* s = dynamic_cast<LetStmt*>(stmt.get()))    return execLet(*s);
    if (auto* s = dynamic_cast<IfStmt*>(stmt.get()))     return execIf(*s);
    if (auto* s = dynamic_cast<ForStmt*>(stmt.get()))    return execFor(*s);
    if (auto* s = dynamic_cast<RepeatStmt*>(stmt.get())) return execRepeat(*s);
    if (auto* s = dynamic_cast<PrintStmt*>(stmt.get()))  return execPrint(*s);
}

// ─── LET ─────────────────────────────────────────────────────────────────────

void Executor::execLet(const LetStmt& stmt) {
    vlog("EXEC", "LET '" + stmt.name + "' = " + exprToStr(stmt.value));
    Value v = evalExpr(stmt.value);
    variables[stmt.name] = v;
    vlog("VAR",  "  Stored variable '" + stmt.name + "' = " + valueToString(v));
}

// ─── IF ──────────────────────────────────────────────────────────────────────

void Executor::execIf(const IfStmt& stmt) {
    vlog("EXEC", "IF condition: " + exprToStr(stmt.condition));
    Value cond = evalExpr(stmt.condition);
    bool result = valueToBool(cond);
    vlog("EXEC", "  Condition evaluated to: " + std::string(result ? "TRUE → entering block" : "FALSE → skipping block"));
    if (result) {
        vlog("EXEC", "  Executing IF body (" + std::to_string(stmt.body.size()) + " statement(s))");
        for (auto& s : stmt.body) execStmt(s);
    }
}

// ─── REPEAT ──────────────────────────────────────────────────────────────────

void Executor::execRepeat(const RepeatStmt& stmt) {
    vlog("EXEC", "REPEAT " + std::to_string(stmt.count) + " times");
    for (int i = 0; i < stmt.count; i++) {
        vlog("EXEC", "  Iteration " + std::to_string(i + 1) + " / " + std::to_string(stmt.count));
        for (auto& s : stmt.body) execStmt(s);
    }
}

// ─── PRINT ───────────────────────────────────────────────────────────────────

void Executor::execPrint(const PrintStmt& stmt) {
    vlog("EXEC", "PRINT " + exprToStr(stmt.value));
    Value v = evalExpr(stmt.value);
    vlog("EXEC", "  Result: " + valueToString(v));
    std::cout << valueToString(v) << "\n";
}

// ─── FOR ─────────────────────────────────────────────────────────────────────

void Executor::execFor(const ForStmt& stmt) {
    auto it = tables.find(stmt.table);
    if (it == tables.end())
        throw SemanticError("Semantic error: table '" + stmt.table + "' not found");

    const Table& table = it->second;
    vlog("EXEC", "FOR " + stmt.variable + " IN " + stmt.table +
         " — iterating " + std::to_string(table.rows.size()) + " row(s)");

    int rowIdx = 0;
    for (const auto& rawRow : table.rows) {
        vlog("ROW", "  Row " + std::to_string(++rowIdx) + ":");
        std::unordered_map<std::string, Value> rowCtx;
        for (size_t i = 0; i < table.columns.size(); i++) {
            rowCtx[table.columns[i]] = rawRow[i];
            vlog("ROW", "    " + table.columns[i] + " = " + valueToString(rawRow[i]));
        }

        // Inject columns into variable scope
        std::unordered_map<std::string, Value> saved;
        for (const auto& col : table.columns) {
            if (variables.count(col)) saved[col] = variables[col];
            variables[col] = rowCtx[col];
        }

        for (auto& s : stmt.body) execStmt(s);

        // Restore scope
        for (const auto& col : table.columns) {
            if (saved.count(col)) variables[col] = saved[col];
            else variables.erase(col);
        }
    }
}

// ─── SELECT ──────────────────────────────────────────────────────────────────

void Executor::execSelect(const SelectStmt& stmt) {
    // ── Semantic check: table exists ─────────────────────────────────────────
    auto it = tables.find(stmt.table);
    if (it == tables.end())
        throw SemanticError("Semantic error: table '" + stmt.table + "' not found");
    const Table& table = it->second;

    bool selectAll = stmt.columns.empty();

    vlog("EXEC", "SELECT from table '" + stmt.table + "'");

    // ── Semantic check: columns exist ────────────────────────────────────────
    if (!selectAll) {
        vlog("SEMANTIC", "Checking selected columns against table schema:");
        for (const auto& col : stmt.columns) {
            std::string colStr = exprToStr(col.expr);
            vlog("SEMANTIC", "  Column expr: " + colStr);
            if (auto* id = dynamic_cast<IdentifierExpr*>(col.expr.get())) {
                bool found = std::find(table.columns.begin(), table.columns.end(), id->name)
                             != table.columns.end();
                bool isVar = variables.count(id->name) > 0;
                if (!found && !isVar)
                    throw SemanticError("Semantic error: column '" + id->name +
                                        "' does not exist in table '" + stmt.table + "'");
                vlog("SEMANTIC", "    '" + id->name + "' → " +
                     (found ? "table column ✓" : "variable ✓"));
            } else {
                vlog("SEMANTIC", "    Expression (not plain identifier) — evaluated at runtime");
            }
        }
    } else {
        vlog("SEMANTIC", "SELECT * — all " + std::to_string(table.columns.size()) + " columns selected");
    }

    if (stmt.whereClause)
        vlog("SEMANTIC", "WHERE clause: " + exprToStr(stmt.whereClause));
    else
        vlog("SEMANTIC", "No WHERE clause — all rows will be included");

    // ── Row iteration ─────────────────────────────────────────────────────────
    vlog("EXEC", "Scanning " + std::to_string(table.rows.size()) + " row(s)...");
    int passed = 0, filtered = 0;

    for (const auto& rawRow : table.rows) {
        // Build row context
        std::unordered_map<std::string, Value> rowCtx;
        for (size_t i = 0; i < table.columns.size(); i++)
            rowCtx[table.columns[i]] = rawRow[i];

        // Log row contents
        if (verbose) {
            std::string rowStr = "  Row [ ";
            for (size_t i = 0; i < table.columns.size(); i++) {
                rowStr += table.columns[i] + "=" + valueToString(rawRow[i]);
                if (i + 1 < table.columns.size()) rowStr += " | ";
            }
            rowStr += " ]";
            vlog("ROW", rowStr);
        }

        // WHERE filter
        if (stmt.whereClause) {
            vlog("FILTER", "  Evaluating WHERE: " + exprToStr(stmt.whereClause));
            Value cond = evalExpr(stmt.whereClause, rowCtx);
            bool pass = valueToBool(cond);
            vlog("FILTER", "  → " + std::string(pass ? "PASS ✓" : "SKIP ✗"));
            if (!pass) { filtered++; continue; }
        }

        passed++;

        // Project columns
        std::vector<std::string> output;
        if (selectAll) {
            for (const auto& v : rawRow) output.push_back(valueToString(v));
        } else {
            for (const auto& col : stmt.columns) {
                Value v = evalExpr(col.expr, rowCtx);
                output.push_back(valueToString(v));
            }
        }

        if (verbose) {
            std::string outStr = "  Output: ";
            for (size_t i = 0; i < output.size(); i++) {
                outStr += output[i];
                if (i + 1 < output.size()) outStr += "  |  ";
            }
            vlog("EXEC", outStr);
        }

        for (size_t i = 0; i < output.size(); i++) {
            std::cout << output[i];
            if (i + 1 < output.size()) std::cout << "\t";
        }
        std::cout << "\n";
    }

    vlog("EXEC", "Scan complete — " + std::to_string(passed) + " row(s) matched, " +
         std::to_string(filtered) + " filtered out");
}
