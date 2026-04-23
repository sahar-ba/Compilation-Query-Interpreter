CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2
SRC      = src/token.cpp src/lexer.cpp src/parser.cpp src/executor.cpp src/ast_printer.cpp src/first_follow.cpp src/main.cpp
TARGET   = miniquery

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SRC)

clean:
	rm -f $(TARGET)

.PHONY: all clean
