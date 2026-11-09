# Test delle librerie crsf_parser, mpu6500_math e interval con doctest,
# compilati per il Mac.
#   make -C test_host          # compila build/crsf_tests, build/mpu6500_tests
#                              # e build/interval_tests
#   make -C test_host test     # compila ed esegue
#   make -C test_host clean
# I binari sono compilati con -g -O0: debuggabili con lldb o dalle config
# VS Code "Debug host tests (doctest)", "Debug host tests mpu6500 (doctest)"
# e "Debug host tests interval (doctest)".

CXX      ?= c++
CXXFLAGS ?= -std=c++17 -g -O0 -Wall -Wextra
CRSF_DIR  = ../lib/crsf_parser/src
MPU_DIR   = ../lib/mpu6500_math/src
INT_DIR   = ../lib/interval/src
INCLUDES  = -I$(CRSF_DIR) -I$(MPU_DIR) -I$(INT_DIR) -I../test/common -Ithird_party

CRSF_SRCS = test_crsf.cpp $(CRSF_DIR)/crsf_parser.cpp $(CRSF_DIR)/crsf_utils.cpp
MPU_SRCS  = test_mpu6500.cpp $(MPU_DIR)/mpu6500_math.cpp
INT_SRCS  = test_interval.cpp $(INT_DIR)/interval.cpp

CRSF_BIN  = build/crsf_tests
MPU_BIN   = build/mpu6500_tests
INT_BIN   = build/interval_tests

# Da lista di sorgenti a lista di oggetti in build/.
objs = $(patsubst %.cpp,build/%.o,$(notdir $(1)))

VPATH = . $(CRSF_DIR) $(MPU_DIR) $(INT_DIR)

.PHONY: all test clean

all: $(CRSF_BIN) $(MPU_BIN) $(INT_BIN)

$(CRSF_BIN): $(call objs,$(CRSF_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

$(MPU_BIN): $(call objs,$(MPU_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

$(INT_BIN): $(call objs,$(INT_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

build/%.o: %.cpp | build
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c -o $@ $<

build:
	mkdir -p build

test: all
	./$(CRSF_BIN)
	./$(MPU_BIN)
	./$(INT_BIN)

clean:
	rm -rf build
