# Test delle librerie crsf_parser e mpu6500_math con doctest, compilati per il
# Mac.
#   make -C test_host          # compila build/crsf_tests e build/mpu6500_tests
#   make -C test_host test     # compila ed esegue
#   make -C test_host clean
# I binari sono compilati con -g -O0: debuggabili con lldb o dalle config
# VS Code "Debug host tests (doctest)" e "Debug host tests mpu6500 (doctest)".

CXX      ?= c++
CXXFLAGS ?= -std=c++17 -g -O0 -Wall -Wextra
CRSF_DIR  = ../lib/crsf_parser/src
MPU_DIR   = ../lib/mpu6500_math/src
INCLUDES  = -I$(CRSF_DIR) -I$(MPU_DIR) -I../test/common -Ithird_party

CRSF_SRCS = test_crsf.cpp $(CRSF_DIR)/crsf_parser.cpp $(CRSF_DIR)/crsf_utils.cpp
MPU_SRCS  = test_mpu6500.cpp $(MPU_DIR)/mpu6500_math.cpp

CRSF_BIN  = build/crsf_tests
MPU_BIN   = build/mpu6500_tests

# Da lista di sorgenti a lista di oggetti in build/.
objs = $(patsubst %.cpp,build/%.o,$(notdir $(1)))

VPATH = . $(CRSF_DIR) $(MPU_DIR)

.PHONY: all test clean

all: $(CRSF_BIN) $(MPU_BIN)

$(CRSF_BIN): $(call objs,$(CRSF_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

$(MPU_BIN): $(call objs,$(MPU_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

build/%.o: %.cpp | build
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c -o $@ $<

build:
	mkdir -p build

test: all
	./$(CRSF_BIN)
	./$(MPU_BIN)

clean:
	rm -rf build
