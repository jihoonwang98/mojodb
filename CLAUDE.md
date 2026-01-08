- Language: C11
- Compiler: GCC
- Build System: Make

# Commands

## Build
- `make` - Compile the project
- `make clean` - Remove build artifacts
- `make test` - Run all tests
- `make valgrind` - Run tests with memory leak detection

## Testing
- Run specific test: `./build/test_pager`
- Valgrind check: `valgrind --leak-check=full ./build/test_pager`

## Current Phase
- See tasks/phase1.md for detailed task breakdown

## Naming Conventions
- Functions, Variables: snake_case
- Constants/Macros: UPPER_SNAKE_CASE
- Use descriptive variable names that are self-explanatory