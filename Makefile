# MojoDB Makefile

CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -g
INCLUDES = -Iinclude

SRC_DIR = src
BUILD_DIR = build
TEST_DIR = tests
INCLUDE_DIR = include
UNITY_DIR = tests/unity

# Source files
SRCS = $(wildcard $(SRC_DIR)/*.c)
OBJS = $(SRCS:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)

# Unity framework
UNITY_OBJ = $(BUILD_DIR)/unity.o
TEST_INCLUDES = $(INCLUDES) -I$(UNITY_DIR)

# Test files
TEST_SRCS = $(wildcard $(TEST_DIR)/test_*.c)
TEST_BINS = $(TEST_SRCS:$(TEST_DIR)/%.c=$(BUILD_DIR)/%)

# Demo program
DEMO_BIN = $(BUILD_DIR)/demo_phase1

# Main MojoDB executable
MOJODB_BIN = $(BUILD_DIR)/mojodb

# Default target
all: $(BUILD_DIR) $(OBJS) $(MOJODB_BIN)
	@echo "Build complete."

# Create build directory
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# Compile source files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# Compile Unity framework
$(UNITY_OBJ): $(UNITY_DIR)/unity.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(UNITY_DIR) -c $< -o $@

# Compile and link test executables
# Exclude demo_phase1.o and main.o to avoid duplicate main
TEST_OBJS = $(filter-out $(BUILD_DIR)/demo_phase1.o $(BUILD_DIR)/main.o, $(OBJS))
$(BUILD_DIR)/test_%: $(TEST_DIR)/test_%.c $(TEST_OBJS) $(UNITY_OBJ) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(TEST_INCLUDES) $< $(TEST_OBJS) $(UNITY_OBJ) -o $@

# Compile and link demo program
# Exclude demo_phase1.o and main.o from OBJS to avoid duplicate main
DEMO_OBJS = $(filter-out $(BUILD_DIR)/demo_phase1.o $(BUILD_DIR)/main.o, $(OBJS))
$(DEMO_BIN): $(SRC_DIR)/demo_phase1.c $(DEMO_OBJS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) $< $(DEMO_OBJS) -o $@

# Compile and link main MojoDB executable
# Exclude demo_phase1.o and main.o from OBJS, then add main.c
MAIN_OBJS = $(filter-out $(BUILD_DIR)/demo_phase1.o $(BUILD_DIR)/main.o, $(OBJS))
$(MOJODB_BIN): $(SRC_DIR)/main.c $(MAIN_OBJS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) $< $(MAIN_OBJS) -o $@

# Build demo program
demo: $(DEMO_BIN)
	@echo "Demo program built: $(DEMO_BIN)"

# Run demo program
run-demo: $(DEMO_BIN)
	@echo "Running Phase 1 demo..."
	@$(DEMO_BIN)

# Run MojoDB REPL
run: $(MOJODB_BIN)
	@echo "Starting MojoDB..."
	@$(MOJODB_BIN)

# Run all tests with summary statistics
test: $(TEST_BINS)
	@echo "=========================================="
	@echo "🧪 Running all tests..."
	@echo "=========================================="
	@for test in $(TEST_BINS); do \
		echo "Running $$test..."; \
		$$test || exit 1; \
	done 2>&1 | tee /tmp/mojodb_test.log
	@echo ""
	@echo "=========================================="
	@echo "📊 테스트 결과 집계"
	@echo "=========================================="
	@grep -E "^[0-9]+ Tests" /tmp/mojodb_test.log | awk '\
		{tests+=$$1; failures+=$$3; ignored+=$$5} \
		END { \
			printf "  전체 테스트:  %d 개\n", tests; \
			printf "  실패:         %d 개\n", failures; \
			printf "  무시:         %d 개\n", ignored; \
			printf "  통과:         %d 개\n", tests-failures-ignored; \
			print "=========================================="; \
			if (failures==0) print "  ✅ 모든 테스트 통과!"; \
			else print "  ❌ " failures " 개 테스트 실패"; \
			print "==========================================" \
		}'

# Run all tests with valgrind
valgrind: $(TEST_BINS)
	@echo "Running tests with valgrind..."
	@for test in $(TEST_BINS); do \
		echo ""; \
		echo "=== Valgrind: $$test ==="; \
		valgrind --leak-check=full \
		         --show-leak-kinds=all \
		         --track-origins=yes \
		         --error-exitcode=1 \
		         --suppressions=tests/valgrind.supp \
		         $$test || exit 1; \
	done
	@echo ""
	@echo "All tests passed with no memory leaks!"

# Clean build artifacts
clean:
	rm -rf $(BUILD_DIR)/*

.PHONY: all test clean valgrind demo run-demo run