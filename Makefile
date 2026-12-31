CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wconversion
PREFIX   ?= /usr/local

LIB_SRC  := src/log_entry.cpp src/stats.cpp
LIB_OBJ  := $(LIB_SRC:src/%.cpp=build/%.o)

.PHONY: all test clean install sample

all: build/logstat

build/%.o: src/%.cpp src/*.hpp | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/logstat: $(LIB_OBJ) build/main.o
	$(CXX) $(CXXFLAGS) $^ -o $@

build/tests: $(LIB_OBJ) tests/test_main.cpp src/*.hpp
	$(CXX) $(CXXFLAGS) $(LIB_OBJ) tests/test_main.cpp -o $@

test: build/tests
	./build/tests

sample: build/logstat
	./build/logstat --top 5 samples/access.log

install: build/logstat
	install -Dm755 build/logstat $(DESTDIR)$(PREFIX)/bin/logstat

build:
	mkdir -p build

clean:
	rm -rf build
