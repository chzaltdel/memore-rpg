CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -O2 -Iinclude
LDFLAGS :=

ifeq ($(OS),Windows_NT)
	EXE := .exe
	RM := del /q
	MKDIR_OBJ := if not exist obj mkdir obj
	PATH_SEP := \\
else
	EXE :=
	RM := rm -f
	MKDIR_OBJ := mkdir -p obj
	PATH_SEP := /
endif

TARGET := memore-rpg$(EXE)
TEST_TARGET := test_runner$(EXE)

CORE_SRCS := \
	src/ansi.cpp \
	src/game.cpp \
	src/loader.cpp \
	src/loop.cpp \
	src/names.cpp \
	src/parser.cpp \
	src/render.cpp \
	src/rng.cpp \
	src/summary.cpp \
	src/validate.cpp

CORE_OBJS := $(patsubst src/%.cpp,obj/%.o,$(CORE_SRCS))
MAIN_OBJ := obj/main.o
TEST_OBJ := obj/test_main.o

.PHONY: all test clean

all: $(TARGET)

$(TARGET): $(CORE_OBJS) $(MAIN_OBJ)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_TARGET): $(CORE_OBJS) $(TEST_OBJ)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

obj/%.o: src/%.cpp
	@$(MKDIR_OBJ)
	$(CXX) $(CXXFLAGS) -c $< -o $@

obj/test_main.o: tests/test_main.cpp
	@$(MKDIR_OBJ)
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: $(TEST_TARGET)
	.$(PATH_SEP)$(TEST_TARGET)

clean:
ifeq ($(OS),Windows_NT)
	@if exist obj rmdir /s /q obj
	@if exist $(TARGET) del /q $(TARGET)
	@if exist $(TEST_TARGET) del /q $(TEST_TARGET)
else
	rm -rf obj $(TARGET) $(TEST_TARGET)
endif
