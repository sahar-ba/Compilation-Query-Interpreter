#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <iomanip>
#include <cstring>
#include <dirent.h>
#include "lexer.h"
#include "parser.h"
#include "executor.h"
#include "ast_printer.h"
#include "first_follow.h"

// ─── ANSI colours ─────────────────────────────────────────────────────────────
#define CLR_RESET    "\033[0m"
#define CLR_BOLD     "\033[1m"
#define CLR_CYAN     "\033[38;2;99;154;171m"      // #639fab - Steel Blue
#define CLR_YELLOW   "\033[38;2;187;205;229m"     // #bbcde5 - Light Blue
#define CLR_GREEN    "\033[38;2;30;56;136m"       // #1e3888 - Navy Blue
#define CLR_BLUE     "\033[38;2;255;255;255m"     // #ffffff - White
#define CLR_MAGENTA  "\033[38;2;146;20;12m"       // #92140c - Dark Red
#define CLR_RED "\033[38;2;251;54;64m"            // #fb3640 - Red
#define CLR_GRAY "\033[38;2;99;154;171m"          // #639fab - Steel Blue

#define CLR_WHITE   "\033[97m"
#define CLR_BG_BLUE "\033[44m"



// ─── Helpers ──────────────────────────────────────────────────────────────────

std::string readFile(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) {
        std::cerr << CLR_RED << "Error: cannot open file '" << path << "'" << CLR_RESET << "\n";
        std::exit(1);
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

void banner(const std::string& title, const std::string& colour = CLR_CYAN) {
    std::string line(90, '=');
    std::cerr << "\n" << colour << CLR_RED
              << line << "\n"
              << "                " << title << "\n"
              << line
              << CLR_RESET << "\n";
}

void step(int n, const std::string& label, const std::string& colour = CLR_CYAN) {
    std::cerr << colour << CLR_BOLD
              << "\n[ PHASE " << n << " ] " << label
              << CLR_RESET << "\n"
              << CLR_GRAY << std::string(40, '-') << CLR_RESET << "\n";
}

void ok(const std::string& msg) {
    std::cerr << CLR_GREEN << CLR_BOLD << "  ✓ " << CLR_RESET
              << CLR_GREEN << msg << CLR_RESET << "\n";
}

// ─── Token printer ───────────────────────────────────────────────────────────

void printTokenTable(const std::vector<Token>& tokens) {
    // Column widths
    const int wLine = 5, wType = 18, wVal = 20;
    auto hdr = [&](const std::string& s, int w) {
        std::cerr << CLR_BOLD << CLR_WHITE << std::left << std::setw(w) << s << CLR_RESET;
    };
    std::cerr << CLR_GRAY << "  ";
    hdr("LINE", wLine); hdr("TYPE", wType); hdr("VALUE", wVal);
    std::cerr << "\n  " << std::string(wLine + wType + wVal, '-') << CLR_RESET << "\n";

    int row = 0;
    for (const auto& t : tokens) {
        if (t.type == TokenType::END_OF_FILE) break;
        std::string rowColour = (row++ % 2 == 0) ? CLR_GRAY : "";
        std::cerr << rowColour << "  "
                  << std::left << std::setw(wLine) << t.line
                  << std::setw(wType) << tokenTypeName(t.type)
                  << std::setw(wVal)  << ("'" + t.value + "'")
                  << CLR_RESET << "\n";
    }
    std::cerr << "\n";
}

// ─── Source printer (with line numbers) ──────────────────────────────────────

void printSource(const std::string& source) {
    std::istringstream ss(source);
    std::string line;
    int n = 1;
    while (std::getline(ss, line)) {
        if (!line.empty() && line[0] == '-' && line.size() > 1 && line[1] == '-') {
            std::cerr << CLR_GRAY;
        } else {
            std::cerr << CLR_RESET;
        }
        std::cerr << "  " << CLR_GRAY << std::setw(3) << n++ << " │  " << CLR_RESET << line << "\n";
    }
    std::cerr << CLR_RESET;
}

// ─── Helper: Get directory path from full path ────────────────────────────────

std::string getDirectoryPath(const std::string& path) {
    size_t lastSlash = path.rfind('\\');
    if (lastSlash == std::string::npos) lastSlash = path.rfind('/');
    if (lastSlash == std::string::npos) return "";
    return path.substr(0, lastSlash);
}

// ─── Helper: Get file extension ───────────────────────────────────────────────

std::string getFileExtension(const std::string& filename) {
    size_t pos = filename.rfind('.');
    if (pos == std::string::npos) return "";
    return filename.substr(pos);
}

// ─── Helper: Get filename without extension ────────────────────────────────────

std::string getFilenameStem(const std::string& filename) {
    size_t lastSlash = filename.rfind('\\');
    if (lastSlash == std::string::npos) lastSlash = filename.rfind('/');
    size_t start = (lastSlash == std::string::npos) ? 0 : lastSlash + 1;
    
    size_t dot = filename.rfind('.');
    if (dot == std::string::npos || dot < start) {
        return filename.substr(start);
    }
    return filename.substr(start, dot - start);
}

// ─── Helper: Get just the filename ────────────────────────────────────────────

std::string getFilename(const std::string& path) {
    size_t lastSlash = path.rfind('\\');
    if (lastSlash == std::string::npos) lastSlash = path.rfind('/');
    return (lastSlash == std::string::npos) ? path : path.substr(lastSlash + 1);
}

// ─── CSV auto-loader ─────────────────────────────────────────────────────────

void autoLoadCSV(Executor& exec, const std::string& queryDir, bool verbose) {
    if (queryDir.empty()) return;
    try {
        DIR* dir = opendir(queryDir.c_str());
        if (!dir) return;
        
        struct dirent* entry;
        while ((entry = readdir(dir)) != NULL) {
            std::string filename = entry->d_name;
            if (getFileExtension(filename) == ".csv") {
                std::string fullPath = queryDir + "/" + filename;
                std::string tableName = getFilenameStem(filename);
                try {
                    exec.loadCSV(fullPath, tableName);
                    if (!verbose)
                        std::cerr << CLR_BLUE << "  [TABLE] " << CLR_RESET
                                  << "Loaded '" << tableName << "' from " << filename << "\n";
                } catch (const std::exception& e) {
                    std::cerr << CLR_YELLOW << "  [WARN] " << e.what() << CLR_RESET << "\n";
                }
            }
        }
        closedir(dir);
    } catch (...) {}
}

// ─── Main ─────────────────────────────────────────────────────────────────────

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << CLR_CYAN << CLR_BOLD << "MiniQuery Compiler v1.0" << CLR_RESET << "\n\n";
        std::cerr << "Usage: " << CLR_BOLD << "miniquery <file.mq> [options]" << CLR_RESET << "\n\n";
        std::cerr << "Options:\n";
        std::cerr << "  " << CLR_YELLOW << "--verbose" << CLR_RESET
                  << "           Show full compilation pipeline (tokens, AST phases, row filtering)\n";
        std::cerr << "  " << CLR_YELLOW << "--tokens" << CLR_RESET
                  << "            Print token table only (lexer output)\n";
        std::cerr << "  " << CLR_YELLOW << "--ast" << CLR_RESET
                  << "               Print the abstract syntax tree (parser output)\n";
        std::cerr << "  " << CLR_YELLOW << "--grammar" << CLR_RESET
                  << "           Print the LL(1) grammar of MiniQuery\n";
        std::cerr << "  " << CLR_YELLOW << "--first-follow" << CLR_RESET
                  << "      Print PREMIER (FIRST) and SUIVANT (FOLLOW) sets\n";
        std::cerr << "  " << CLR_YELLOW << "--csv file:table" << CLR_RESET
                  << "    Load a CSV file as a named table\n\n";
        std::cerr << "Examples:\n";
        std::cerr << "  miniquery query.mq --csv data/students.csv:students\n";
        std::cerr << "  miniquery query.mq --csv data/students.csv:students --verbose\n";
        return 1;
    }

    std::string queryFile = argv[1];
    bool verbose   = false;
    bool showTokens = false;
    bool showAst = false;
    bool showGrammar = false;
    bool showFirstFollow = false;
    std::vector<std::pair<std::string,std::string>> extraCSV;

    for (int i = 2; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--verbose") {
            verbose = true;
        } else if (arg == "--tokens") {
            showTokens = true;
        } else if (arg == "--ast") {
            showAst = true;
        } else if (arg == "--grammar") {
            showGrammar = true;
        } else if (arg == "--first-follow") {
            showFirstFollow = true;
        } else if (arg == "--csv" && i + 1 < argc) {
            std::string spec = argv[++i];
            auto colon = spec.rfind(':');  // Find LAST colon (not first) to handle Windows paths like C:\path\file.csv:table
            if (colon == std::string::npos) {
                std::cerr << CLR_RED << "Error: --csv format is file.csv:tablename" << CLR_RESET << "\n";
                return 1;
            }
            extraCSV.push_back({ spec.substr(0, colon), spec.substr(colon + 1) });
        }
    }

    if (verbose) {
        banner("MiniQuery Compiler  —  " + queryFile, CLR_CYAN);
    }

    // ── PHASE 0: Read source ──────────────────────────────────────────────────
    std::string source = readFile(queryFile);
    if (verbose) {
        step(0, "SOURCE FILE", CLR_BLUE);
        printSource(source);
    }

    // ── PHASE 1: Lexical Analysis ─────────────────────────────────────────────
    if (verbose) step(1, "LEXICAL ANALYSIS  (Tokenisation)", CLR_CYAN);

    std::vector<Token> tokens;
    try {
        Lexer lexer(source);
        tokens = lexer.tokenize();
    } catch (const LexicalError& e) {
        std::cerr << CLR_RED << CLR_BOLD << "\n[LEXICAL ERROR] " << CLR_RESET
                  << CLR_RED << e.what() << CLR_RESET << "\n";
        return 1;
    }

    if (verbose) {
        ok("Tokenisation successful — " + std::to_string(tokens.size() - 1) + " token(s) produced");
        printTokenTable(tokens);
    } else if (showTokens) {
        std::cerr << "\n";
        printTokenTable(tokens);
    }

    // ── PHASE 2: Parsing ──────────────────────────────────────────────────────
    if (verbose) step(2, "SYNTACTIC ANALYSIS  (Parsing → AST)", CLR_YELLOW);

    if (showGrammar || verbose) {
        if (!verbose) std::cerr << "\n";
        printGrammar(std::cerr, miniQueryGrammar());
    }
    if (showFirstFollow || verbose) {
        printFirstFollow(std::cerr, miniQueryGrammar());
    }

    Program program;
    try {
        Parser parser(tokens);
        program = parser.parse();
    } catch (const SyntaxError& e) {
        std::cerr << CLR_RED << CLR_BOLD << "\n[SYNTAX ERROR] " << CLR_RESET
                  << CLR_RED << e.what() << CLR_RESET << "\n";
        return 1;
    }

    if (verbose) {
        ok("Parsing successful — " + std::to_string(program.statements.size()) + " statement(s) in AST");

        // Describe each top-level AST node
        int idx = 0;
        for (const auto& stmt : program.statements) {
            std::string desc = "  Statement #" + std::to_string(++idx) + ": ";
            if      (dynamic_cast<SelectStmt*>(stmt.get())) desc += "SelectStmt (SELECT … FROM … WHERE …)";
            else if (dynamic_cast<LetStmt*>   (stmt.get())) desc += "LetStmt    (LET variable = expr)";
            else if (dynamic_cast<IfStmt*>    (stmt.get())) desc += "IfStmt     (IF condition { body })";
            else if (dynamic_cast<RepeatStmt*>(stmt.get())) desc += "RepeatStmt (REPEAT n { body })";
            else if (dynamic_cast<ForStmt*>   (stmt.get())) desc += "ForStmt    (FOR var IN table { body })";
            else if (dynamic_cast<PrintStmt*> (stmt.get())) desc += "PrintStmt  (PRINT expr)";
            else desc += "UnknownStmt";
            std::cerr << CLR_GRAY << desc << CLR_RESET << "\n";
        }
        std::cerr << "\n";
    }

    if (showAst) {
        if (!verbose) std::cerr << "\n";
        std::cerr << CLR_BOLD << CLR_YELLOW
                  << "Abstract Syntax Tree" << CLR_RESET << "\n"
                  << CLR_GRAY << std::string(40, '-') << CLR_RESET << "\n";
        ASTPrinter printer(std::cerr);
        printer.print(program);
        std::cerr << "\n";
    }

    // ── PHASE 3: Load CSV tables ───────────────────────────────────────────────
    if (verbose) step(3, "TABLE LOADING  (CSV → in-memory tables)", CLR_MAGENTA);

    Executor executor;
    executor.verbose = verbose;

    // Extract directory from query file path
    std::string queryDir = queryFile;
    size_t lastSlash = queryDir.find_last_of("/\\");
    if (lastSlash != std::string::npos) {
        queryDir = queryDir.substr(0, lastSlash);
    } else {
        queryDir = ".";
    }
    autoLoadCSV(executor, queryDir, verbose);

    for (const auto& pair : extraCSV) {
        try {
            executor.loadCSV(pair.first, pair.second);
            if (!verbose)
                std::cerr << CLR_BLUE << "  [TABLE] " << CLR_RESET
                          << "Loaded '" << pair.second << "' from " << pair.first << "\n";
        } catch (const std::exception& e) {
            std::cerr << CLR_RED << CLR_BOLD << "\n[SEMANTIC ERROR] " << CLR_RESET
                      << CLR_RED << e.what() << CLR_RESET << "\n";
            return 1;
        }
    }

    if (verbose) ok("All tables loaded successfully\n");

    // ── PHASE 4: Semantic Analysis + Execution ────────────────────────────────
    if (verbose) step(4, "SEMANTIC ANALYSIS + EXECUTION  (Tree-walking interpreter)", CLR_GREEN);

    if (verbose)
        std::cerr << CLR_GRAY << std::string(60, '-') << CLR_RESET << "\n";

    try {
        executor.execute(program);
    } catch (const SemanticError& e) {
        std::cerr << CLR_RED << CLR_BOLD << "\n[SEMANTIC ERROR] " << CLR_RESET
                  << CLR_RED << e.what() << CLR_RESET << "\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << CLR_RED << CLR_BOLD << "\n[RUNTIME ERROR] " << CLR_RESET
                  << CLR_RED << e.what() << CLR_RESET << "\n";
        return 1;
    }

    if (verbose) {
        std::cerr << CLR_GRAY << std::string(60, '-') << CLR_RESET << "\n";
        ok("Program finished successfully");
        std::cerr << "\n";
    }

    return 0;
}
