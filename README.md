# Citu compiler

Build and run the lexer, parser, semantic analyzer, and code generator as one C++17 executable.

```powershell
g++ -std=c++17 -O2 -I src (Get-ChildItem src -Recurse -Filter *.cpp).FullName -o build\citu.exe
.\build\citu.exe examples\sample.citu
```

The first line compiles every `.cpp` file under `src/` into `build\citu.exe`. From Git Bash, `./build.sh` does the same.

In PowerShell, programs in a folder are run with `.\` in front, such as `.\build\citu.exe`.

Options may be given in any order: `--check` for a brief result, `--ast` to print the abstract syntax tree (AST), `--codegen` to write TAC and assembly, `--run-tac` to run the generated TAC inside the compiler and print the final value of every variable (variables start at zero), and `-O0`, `-O1` or `-O2` to choose the code generation level, `--blocks` to print the basic blocks of the TAC, and `-o program.exe` to build an executable. The default output also includes the parsing trace and symbol table. The process returns a nonzero exit code if any stage fails.

## Tests

The `tests` folder holds small Citu programs and their expected results. `tests/check` runs each program with `--check`, `tests/codegen` runs it with `--codegen` and also compares the `.tac` and `.s` files, and `tests/trace` compares the full parser trace and symbol table, `tests/ast` compares the printed AST, `tests/run` compares the final variable values printed by `--run-tac`, `tests/blocks` compares the basic blocks, and `tests/exe` builds each program with `-o`, runs it and compares what it prints (this needs gcc). Run every test from Git Bash after building:

```bash
tests/run_tests.sh build/citu.exe
```

A test can add options, such as `-O0`, in a `<name>.flags` file next to it; the tests that check plain code use `-O0`. After an intentional change in output, save the new results with `tests/run_tests.sh build/citu.exe --update` and review them with `git diff tests/` before committing. Example programs are in `examples`.

## Code generation

Code generation supports the whole language: `jabtak` loops with `nikal`, `agar`/`magar` blocks and straight-line code with variables of every type (`int16`, `int32`, `uint16`, `uint32`, `char` and `real`), number literals, parentheses, and addition. Both sides of an addition are first widened to the type chosen by semantic analysis: TAC shows this as `%t1 = (int32) s_2`, and the assembly uses `movsx` for signed and `movzx` for unsigned values. Real values use the SSE registers `xmm0` and `xmm1` (`movsd`, `addsd`); an integer becomes a real through `cvtsi2sd` after it is widened to 64 bits, and each real literal is stored once in the data section (`citu_r1`, ...). A condition becomes a jump past the block when it is false: TAC `if i_1 >= 5 goto L1` and assembly `cmp` with `jge` (signed), `jae` (unsigned) or `ucomisd` with `jae` (real). Both sides of a comparison are first converted to a common type, so `int16 < uint16` is compared as `int32`. `nikal` becomes a jump to the end label of the innermost loop.

```powershell
.\build\citu.exe examples\codegen.citu --codegen
Get-Content examples\codegen.citu.tac
.\build\citu.exe examples\codegen.citu -o build\generated.exe
.\build\generated.exe
```

Generation runs after successful syntax and semantic checks. It writes `<source>.tac` and `<source>.s`. The assembly targets x86-64 GNU assembler syntax, using Intel instruction notation, and was verified with the installed MinGW GCC toolchain.

Each variable is named after its declaration, in declaration order, such as `x_1` and `y_2`, so variables with the same name in different blocks get separate storage. At `-O0` each addition produces an explicit temporary such as `%t1`, followed by a copy for the update, and constant expressions keep their add instructions. Loads, stores and data slots use the size of each type (1, 2, 4 or 8 bytes). Variable and temporary storage starts at zero, and integer overflow keeps the low 8, 16 or 32 bits of the result's type. The generated code is a function named `citu_main`, and the assembly also contains a table, `citu_variables`, with the name, type and address of every declared variable.

## Executables

`-o program.exe` compiles the program and turns it into an executable. gcc does the assembling and linking: it links the generated `.s` file with the Citu runtime (`runtime.cpp`, a short C program stored inside the compiler) and the C library. The runtime provides `main`, calls `citu_main`, and then prints the final value of every variable from the `citu_variables` table, in the same form as `--run-tac`:

```powershell
.\build\citu.exe examples\codegen2.citu -o build\codegen2.exe
.\build\codegen2.exe
```

Compiling and linking can also be separate steps. `-c` compiles a program into an object file, `<source>.o`: one compiled part, holding `citu_main` and the variables but no `main`. `--link` joins object files with the runtime into an executable, connecting every name one part uses with the part that defines it:

```powershell
.\build\citu.exe examples\codegen2.citu -c
.\build\citu.exe --link examples\codegen2.citu.o -o build\codegen2.exe
```

gcc must be on the `PATH`; another gcc command can be chosen with the environment variable `CITU_GCC`. This was checked on Windows with MinGW gcc: `examples\codegen2.citu` built with `-o` prints

```text
i_1 : uint16 = 8
sum_2 : int32 = 76
evens_3 : int16 = 7
average_4 : real = 76.5
last_5 : char = 65
```

The full path from a Citu program to a running executable is:

```text
program.citu -> lexer -> parser -> AST -> semantic analysis -> TAC (-O1 Code Gen 2, -O2 optimizer)
  -> x86-64 assembly (program.citu.s) -> gcc: object file (program.citu.o)
  -> gcc: link with the runtime and the C library -> program.exe
```

## Code Gen 2 (-O1)

`-O1` is the default for `--codegen` and `--run-tac`; `-O0` gives the plain Code Gen 1 style, where every operation uses a temporary that is stored and loaded again. `-O1` keeps the meaning of `-O0` and makes small improvements while generating code:

- An assignment writes the result of its last operation straight into the variable: `x_1 = a_2 + b_3` instead of `%t1 = a_2 + b_3` followed by `x_1 = %t1`.
- Additions of two constants are computed while compiling, with the same wraparound and double arithmetic the program would use: `x medalo 2 + 3;` becomes `x_1 = 5`.
- Integer constants go inside instructions as immediates: `add ax, 1`, `cmp ax, 5` and `mov WORD PTR [rip + citu_var_x_1], 5` instead of loading the number into a register first. A constant on the left of an addition moves to the right.
- A temporary that is read only by the next instruction stays in its register instead of being stored and loaded again, and gets no data slot. The selector also remembers which value register A (rax or xmm0) still holds and skips loading it again; it forgets this at every label, because code can arrive there from elsewhere.

`examples/codegen2.citu` uses every feature: at `-O0` it gives 33 lines of TAC and 137 lines of assembly, at `-O1` 25 and 61. Compare them with:

```bash
build/citu.exe examples/codegen2.citu --codegen -O0
build/citu.exe examples/codegen2.citu --codegen
build/citu.exe examples/codegen2.citu --run-tac
```

## Optimizer (-O2)

`-O2` runs an optimizer on the TAC after it is generated (`optimizer.cpp`), repeating its passes until none of them changes anything. It first splits the TAC into basic blocks (`tac_blocks.cpp`): runs of instructions that always execute from top to bottom, starting at a label or after a jump. Each block's successors are the blocks that can run right after it, which together form the control flow graph. `--blocks` prints them, for example `build/citu.exe examples/sample.citu --blocks -O0`.

Optimizer 1 works inside each basic block (`opt_local.cpp`), where instructions always run in order:

- Constant propagation: a variable or temporary known to hold a constant is replaced by that constant, and additions and conversions of constants are computed, so `a_1 = 4; b_2 = a_1 + 1` becomes `a_1 = 4; b_2 = 5`.
- Copy propagation: after `a_1 = c_3`, later reads of `a_1` in the same block read `c_3` directly, until either of them is written again.
- Common subexpression elimination: when a block computes the same addition (in either order) or the same conversion again and none of its operands changed, the second computation becomes a copy of the first result, so `x = a + b + u; y = b + a + u` gives `y_4 = x_3`.
- Unused temporaries: an instruction that computes a temporary nobody reads is deleted, and so is a copy of a variable into itself. Temporaries belong to one statement, so a temporary with no reads anywhere is never needed.

Optimizer 2 works across blocks (`opt_global.cpp`):

- Jump clean-up: a condition on two constants is decided while compiling (it becomes `goto` or disappears), a jump to the next line is removed, code after a `goto` that no label leads to is removed, a jump to a label that only jumps again goes straight to the final target, and labels nothing jumps to are removed. Fewer labels mean longer blocks, which gives Optimizer 1 more to work with.
- Liveness and dead stores: liveness analysis finds, for each block, the variables and temporaries whose value may still be read later; every declared variable is live at the end of the program, because its final value is the result. A copy, addition or conversion whose result is not live is removed, so `x = 1; x = y + 2` keeps only the second store. `--blocks` shows the live set at the end of each block.

`examples/optimizer.citu` exercises every pass (a value overwritten before it is read, an `agar` that can never run, a repeated sum inside a loop, `nikal`). Its size at each level, with identical results:

| Level | TAC lines | Assembly lines |
|---|---|---|
| `-O0` | 33 | 123 |
| `-O1` | 29 | 76 |
| `-O2` | 21 | 69 |

```bash
build/citu.exe examples/optimizer.citu --codegen -O2
build/citu.exe examples/optimizer.citu --blocks -O2
build/citu.exe examples/optimizer.citu --run-tac -O2
```

## Semantic rules

- Declare a variable before using it. A name can be declared once per block.
- Each `shro` block has its own scope. Inner declarations can shadow outer names. The `agar` and `magar` branches have separate scopes.
- `nikal` requires an enclosing `jabtak` loop.
- Assignments accept the same type, widening conversions, and integer constants that fit the target. `real` accepts all supported numeric types. A real expression requires a real target.
- Integer ranges are `int16` (-32768 to 32767), `uint16` (0 to 65535), `int32` (-2147483648 to 2147483647), and `uint32` (0 to 4294967295). `char` is treated as an unsigned 8-bit numeric type (0 to 255). Real literals use the finite range of C++ `double`.
- Addition is checked left to right. Integral operands use the smallest supported integer type covering their ranges, starting with `int16`. Constant operands use their actual values for this choice. Mixed operands that need a wider range use `real`. Constant integer additions are checked against `uint32`.
- The current grammar declares scalar variables. Indexing a declared scalar produces a semantic error. Comparisons accept numeric operands.

## Source files

The source code is in `src/`, one folder per stage, with `main.cpp` at the top running the stages in order. `#include` lines are written from `src/` (for example `#include "common/citu.h"`), so the build passes `-I src`.

| Folder | Files | Stage |
| --- | --- | --- |
| `src/` | `main.cpp` | driver: options, runs every stage |
| `src/common/` | `citu.h`, `types.h`, `types.cpp` | shared by several stages: tokens, grammar symbols, parse tree nodes, type rules |
| `src/lexer/` | `lexer.cpp` | Phase 2: lexer |
| `src/parser/` | `parser.cpp` | Phase 2: LL(1) parser |
| `src/ast/` | `ast.h`, `ast_builder.cpp`, `ast_print.cpp` | abstract syntax tree, used by the later stages |
| `src/semantic/` | `semantic.h`, `semantic.cpp` | Phase 3: semantic analyzer |
| `src/codegen/` | `codegen.*`, `tac.*`, `tac_gen.cpp`, `tac_run.*`, `machine.h`, `isel.cpp`, `asm_print.cpp` | Phase 4: TAC, `--run-tac`, instruction selection, assembly |
| `src/optimizer/` | `optimizer.*`, `tac_blocks.*`, `opt_common.*`, `opt_local.*`, `opt_global.*` | Phase 5: Optimizer 1 and 2 |
| `src/linker/` | `linker.*`, `runtime.*` | Phase 6: executables through gcc |

`main.cpp` reads the command line and the source file, then runs the stages in order and stops at the first failure. `lexer.cpp` splits the source text into tokens and retains token spellings and source positions. `parser.cpp` builds the existing conflict-free LL(1) table and a parse tree. `ast_builder.cpp` turns the parse tree into an AST that keeps only the meaning of the program (declarations, assignments, additions, agar/magar, jabtak and nikal); it is the only file besides the parser that depends on the order of children in each grammar rule, and it refuses nesting deeper than 1000 levels. `ast.h` defines the AST and `ast_print.cpp` prints it for `--ast`. `semantic.cpp` checks the AST: each block opens a scope in a `ScopeStack`, every variable use is linked to its declaration, and the expression types are recorded in the AST; it returns the symbol table. `types.cpp` holds the type rules it uses. Code generation has three parts: `tac_gen.cpp` turns the checked AST into three-address code (TAC; temporaries are numbered from left to right), `tac.h`/`tac.cpp` define and print TAC, `isel.cpp` chooses x86-64 instructions for each TAC instruction and stores them as data (`machine.h`: `MachineInstr`, `DataItem`), and `asm_print.cpp` prints that list as GNU assembly. Keeping the instructions as data lets a later stage encode the same list into machine-code bytes. `codegen.cpp` runs them in order and writes the `.tac` and `.s` files. `tac_run.cpp` is a small TAC interpreter used by `--run-tac`, so results can be checked without assembling, and so optimized and unoptimized code can be compared. `citu.h` contains the tokens, grammar symbols and parse tree shared by the lexer, parser and AST builder. After the AST builder, no stage reads the parse tree.

The semantic pass performs one tree traversal and uses an ordered map for visible names. With fixed-length names, its worst-case time is O(n log n) and its memory use is O(n). Full parsing traces retain their O(n^2) output cost. Definite-assignment analysis and runtime overflow checking are future work.
