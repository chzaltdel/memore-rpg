JAVAC := javac
JAVA := java
JAR := jar

SRC_DIR := src
TEST_DIR := tests
BUILD_DIR := build
CLASSES_DIR := $(BUILD_DIR)/classes
TEST_CLASSES_DIR := $(BUILD_DIR)/test-classes
TARGET := memore-rpg.jar

SRCS := $(wildcard $(SRC_DIR)/proglang/*.java)
TEST_SRCS := $(wildcard $(TEST_DIR)/proglang/*.java)

.PHONY: all compile test run clean

all: $(TARGET)

compile:
	@if not exist "$(CLASSES_DIR)" mkdir "$(CLASSES_DIR)"
	$(JAVAC) -encoding UTF-8 -d "$(CLASSES_DIR)" $(SRCS)

$(TARGET): compile
	$(JAR) --create --file "$(TARGET)" --main-class proglang.Main -C "$(CLASSES_DIR)" .

test: compile
	@if not exist "$(TEST_CLASSES_DIR)" mkdir "$(TEST_CLASSES_DIR)"
	$(JAVAC) -encoding UTF-8 -cp "$(CLASSES_DIR)" -d "$(TEST_CLASSES_DIR)" $(TEST_SRCS)
	$(JAVA) -ea -Dfile.encoding=UTF-8 -Dstdout.encoding=UTF-8 -cp "$(CLASSES_DIR);$(TEST_CLASSES_DIR)" proglang.TestMain

run: $(TARGET)
	$(JAVA) -Dfile.encoding=UTF-8 -Dstdout.encoding=UTF-8 -jar "$(TARGET)"

clean:
	@if exist "$(BUILD_DIR)" rmdir /s /q "$(BUILD_DIR)"
	@if exist "$(TARGET)" del /q "$(TARGET)"
