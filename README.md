# Citu compiler

Build and run the lexer, parser, semantic analyzer, and code generator as one C++17 executable.

```powershell
g++ -std=c++17 main.cpp lexer.cpp parser.cpp ast_builder.cpp ast_print.cpp semantic.cpp semantic_ast.cpp types.cpp codegen.cpp -o build/citu.exe
.\build\citu.exe examples\sample.citu
```

Add `--check` for a brief result, or `--ast` to print the abstract syntax tree (AST). The default output also includes the parsing trace and symbol table. The process returns a nonzero exit code if any stage fails.

## Tests

The `tests` folder holds small Citu programs and their expected results. `tests/check` runs each program with `--check`, `tests/codegen` runs it with `--codegen` and also compares the `.tac` and `.s` files, and `tests/trace` compares the full parser trace and symbol table, and `tests/ast` compares the printed AST. Run every test from Git Bash after building:

```bash
tests/run_tests.sh build/citu.exe
```

After an intentional change in output, save the new results with `tests/run_tests.sh build/citu.exe --update` and review them with `git diff tests/` before committing. Example programs are in `examples`.

## Code Gen 1 starter

The first increment supports straight-line `int16` declarations, updates, variable references, integer literals, parentheses, and addition. Unsupported constructs report a code generation error.

```powershell
.\build\citu.exe examples\codegen.citu --codegen
Get-Content examples\codegen.citu.tac
gcc examples\codegen.citu.s -o build/generated.exe
.\build\generated.exe
```

Generation runs after successful syntax and semantic checks. It writes `<source>.tac` and `<source>.s`. The assembly targets x86-64 GNU assembler syntax, using Intel instruction notation, and was verified with the installed MinGW GCC toolchain.

Each addition produces an explicit temporary such as `%t1`, followed by a copy for the update. Constant expressions retain their arithmetic instructions. The assembly uses 16-bit loads, additions, and stores. Variable and temporary storage starts at zero, and runtime overflow follows the low 16 bits of the result. The generated `main` returns zero.

While the semantic analyzer moves from the parse tree to the AST, both versions are built. Set the environment variable `CITU_NEW_SEMA=1` to use the AST-based analyzer in `semantic_ast.cpp`, for example `CITU_NEW_SEMA=1 tests/run_tests.sh build/citu.exe` in Git Bash. It performs every check of `semantic.cpp`, using the type rules in `types.cpp`. The only visible difference is that several errors inside one expression are reported from left to right.

## Semantic rules

- Declare a variable before using it. A name can be declared once per block.
- Each `shro` block has its own scope. Inner declarations can shadow outer names. The `agar` and `magar` branches have separate scopes.
- `nikal` requires an enclosing `jabtak` loop.
- Assignments accept the same type, widening conversions, and integer constants that fit the target. `real` accepts all supported numeric types. A real expression requires a real target.
- Integer ranges are `int16` (-32768 to 32767), `uint16` (0 to 65535), `int32` (-2147483648 to 2147483647), and `uint32` (0 to 4294967295). `char` is treated as an unsigned 8-bit numeric type (0 to 255). Real literals use the finite range of C++ `double`.
- Addition is checked left to right. Integral operands use the smallest supported integer type covering their ranges, starting with `int16`. Constant operands use their actual values for this choice. Mixed operands that need a wider range use `real`. Constant integer additions are checked against `uint32`.
- The current grammar declares scalar variables. Indexing a declared scalar produces a semantic error. Comparisons accept numeric operands.

## Source files

`main.cpp` reads the command line and the source file, then runs the stages in order and stops at the first failure. `lexer.cpp` splits the source text into tokens and retains token spellings and source positions. `parser.cpp` builds the existing conflict-free LL(1) table and a parse tree. `ast_builder.cpp` turns the parse tree into an AST that keeps only the meaning of the program (declarations, assignments, additions, agar/magar, jabtak and nikal); it is the only file besides the parser that depends on the order of children in each grammar rule, and it refuses nesting deeper than 1000 levels. `ast.h` defines the AST and `ast_print.cpp` prints it for `--ast`. `semantic.cpp` walks that tree with an explicit stack and maintains a symbol table. `codegen.cpp` lowers the validated tree to TAC instructions and translates those instructions to assembly. `citu.h` contains the shared structures and stage interfaces.

The semantic pass performs one tree traversal and uses an ordered map for visible names. With fixed-length names, its worst-case time is O(n log n) and its memory use is O(n). Full parsing traces retain their O(n^2) output cost. Definite-assignment analysis and runtime overflow checking are future work.
