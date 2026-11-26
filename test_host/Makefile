# Test di lib/fc_core (crsf_parser, mpu6500_math, interval, fc_protocol, pid e
# blackbox_recorder) con doctest, compilati per il Mac.
#   make -C test_host          # compila build/crsf_tests, build/mpu6500_tests,
#                              # build/interval_tests, build/fc_protocol_tests,
#                              # build/pid_tests e build/blackbox_tests
#   make -C test_host test     # compila ed esegue
#   make -C test_host clean
# I binari sono compilati con -g -O0: debuggabili con lldb o dalle config
# VS Code "Debug host tests (doctest)", "Debug host tests mpu6500 (doctest)",
# "Debug host tests interval (doctest)",
# "Debug host tests fc_protocol (doctest)", "Debug host tests pid (doctest)" e
# "Debug host tests blackbox (doctest)".
#
# I .o non sanno da quali header dipendono: dopo aver cambiato un header,
# make clean.

CXX      ?= c++
CXXFLAGS ?= -std=c++17 -g -O0 -Wall -Wextra
CORE_DIR  = ../lib/fc_core/src
INCLUDES  = -I$(CORE_DIR) -I../test/common -Ithird_party

CRSF_SRCS = test_crsf.cpp $(CORE_DIR)/crsf_parser.cpp $(CORE_DIR)/crsf_utils.cpp
MPU_SRCS  = test_mpu6500.cpp $(CORE_DIR)/mpu6500_math.cpp
INT_SRCS  = test_interval.cpp $(CORE_DIR)/interval.cpp
FCP_SRCS  = test_fc_protocol.cpp $(CORE_DIR)/fc_protocol.cpp \
            $(CORE_DIR)/fc_session.cpp
PID_SRCS  = test_pid.cpp $(CORE_DIR)/pid.cpp
BBX_SRCS  = test_blackbox.cpp $(CORE_DIR)/blackbox_recorder.cpp \
            $(CORE_DIR)/fc_protocol.cpp

CRSF_BIN  = build/crsf_tests
MPU_BIN   = build/mpu6500_tests
INT_BIN   = build/interval_tests
FCP_BIN   = build/fc_protocol_tests
PID_BIN   = build/pid_tests
BBX_BIN   = build/blackbox_tests

# Da lista di sorgenti a lista di oggetti in build/.
objs = $(patsubst %.cpp,build/%.o,$(notdir $(1)))

VPATH = . $(CORE_DIR)

.PHONY: all test clean

all: $(CRSF_BIN) $(MPU_BIN) $(INT_BIN) $(FCP_BIN) $(PID_BIN) $(BBX_BIN)

$(CRSF_BIN): $(call objs,$(CRSF_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

$(MPU_BIN): $(call objs,$(MPU_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

$(INT_BIN): $(call objs,$(INT_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

$(FCP_BIN): $(call objs,$(FCP_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

$(PID_BIN): $(call objs,$(PID_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

$(BBX_BIN): $(call objs,$(BBX_SRCS))
	$(CXX) $(CXXFLAGS) -o $@ $^

build/%.o: %.cpp | build
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c -o $@ $<

build:
	mkdir -p build

test: all
	./$(CRSF_BIN)
	./$(MPU_BIN)
	./$(INT_BIN)
	./$(FCP_BIN)
	./$(PID_BIN)
	./$(BBX_BIN)

clean:
	rm -rf build
