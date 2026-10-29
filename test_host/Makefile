# Test della libreria crsf_parser con doctest, compilati per il Mac.
#   make -C test_host          # compila build/crsf_tests
#   make -C test_host test     # compila ed esegue
#   make -C test_host clean
# Il binario è compilato con -g -O0: debuggabile con lldb o dalla config
# VS Code "Debug host tests (doctest)".

CXX      ?= c++
CXXFLAGS ?= -std=c++17 -g -O0 -Wall -Wextra
LIB_DIR   = ../lib/crsf_parser/src
INCLUDES  = -I$(LIB_DIR) -I../test/common -Ithird_party

SRCS = test_crsf.cpp $(LIB_DIR)/crsf_parser.cpp $(LIB_DIR)/crsf_utils.cpp
OBJS = $(patsubst %.cpp,build/%.o,$(notdir $(SRCS)))
BIN  = build/crsf_tests

VPATH = . $(LIB_DIR)

.PHONY: all test clean

all: $(BIN)

$(BIN): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

build/%.o: %.cpp | build
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c -o $@ $<

build:
	mkdir -p build

test: $(BIN)
	./$(BIN)

clean:
	rm -rf build
