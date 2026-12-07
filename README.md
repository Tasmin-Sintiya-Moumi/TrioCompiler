# TrioCompiler(C, C++, Java)

A compiler project for the Compiler Construction Lab. It compiles a small subset of **C**, **C++** and **Java** through all **six compiler phases**, and shows every phase in a web page.

```
source code -> 1 Lexical -> 2 Syntax -> 3 Semantic -> 4 Intermediate code -> 5 Optimization -> 6 Code generation
               (lexer.l)    (parser.y)   (semantic.c)  (tac.c)   (optimizer.c)   (codegen.c)
```

Each language has its **own** `lexer.l` and `parser.y` (phases 1 and 2). They all build the **same AST**, so
phases 3 to 6 are shared (`compiler/common/`).

## Folder structure

```
MultiLanguageCompiler/
├── frontend/                 the web page (HTML, CSS, JavaScript)
├── compiler/
│   ├── common/               shared by all three languages: ast, symbol_table, semantic, tac,
│   │                         optimizer, codegen, error, main (the driver)
│   ├── c/    lexer.l  parser.y  build.bat  tests/{valid,invalid}
│   ├── cpp/  lexer.l  parser.y  build.bat  tests/{valid,invalid}
│   └── java/ lexer.l  parser.y  build.bat  tests/{valid,invalid}
└── backend/                  Node.js: server.js, routes, controllers, services, utils, tests/run-tests.js, package.json
```

Files not in the original layout: `compiler/common/main.c` (the driver that runs the phases),
`compiler/common/error.c/.h` (error messages) and `backend/tests/run-tests.js` (the automated test runner).

## Windows needed

You need four things: **Node.js**, **gcc**, **flex** and **bison**.

1. **Check** in a new VS Code terminal:
   ```
   gcc --version
   flex --version
   bison --version
   node --version
   ```
   All four must print a version. `bison` must be **3.x or newer** and `flex` **2.6 or newer** (old copies such
   as GnuWin32's Bison 2.4 / Flex 2.5.4 can fail; use the MSYS2 ones above).

Alternative: **WSL** (Ubuntu): `sudo apt install gcc flex bison nodejs npm`, then use the Linux commands below.

## Build the three compilers

In a terminal, from the project folder (the one that contains `frontend`, `compiler`, `backend`):

```
compiler\c\build.bat
compiler\cpp\build.bat
compiler\java\build.bat
```

Each script runs `bison`, then `flex`, then `gcc`, and creates `compiler\<language>\build\<language>_compiler.exe`.

Linux / macOS / WSL (same steps, by hand - shown for C; use `cpp` or `java` instead of `c`):

```
cd compiler/c && mkdir -p build
bison -d -o build/parser.tab.c parser.y
flex -o build/lex.yy.c lexer.l
gcc -w -I../common -Ibuild -o build/c_compiler ../common/*.c build/parser.tab.c build/lex.yy.c
```

## Run the web page

```
cd backend
npm start
```

Open **http://127.0.0.1:3000** in your browser. Pick C, C++ or Java, enter your source code, and put runtime values in the **Program Input** box. Press **Compile & Run** (or Enter). Input values can be separated by spaces or newlines. The box supplies values to C `scanf` and C++ `cin` and scanner for java in the order requested by the program.
The six boxes at the top light up as the code passes each phase (a failing phase turns red). The tabs show
the **Output**, **Tokens**, **AST**, **Symbol table**, **TAC**, **Optimized** code, **Target code** and **Errors**.

we can also run a compiler directly:

```
compiler\c\build\c_compiler.exe compiler\c\tests\valid\valid_while.c
compiler\c\build\c_compiler.exe --opt --asm compiler\c\tests\valid\valid_while.c
```
Options: `--tokens --ast --symbols --tac --opt --asm` (no option = everything).

## Run the tests

```
cd backend
npm test
```

The runner checks:
- every program in `tests/valid` compiles and prints the expected output, **both from the plain TAC and from
  the optimized code** (so the optimizer must not change what a program does);
- every program in `tests/invalid` is rejected with the right kind of error (`invalid_token` -> Lexical,
  `invalid_syntax` and `missing_semicolon` -> Syntax, `undeclared_variable` and `type_mismatch` -> Semantic);
- regression programs for optimizer bugs, the TAC interpreter, and the HTTP API.

A language whose compiler is not built yet is shown as `SKIP`, not as a failure.

## What each phase does (and where)

| # | Phase | File | Output you can see |
|---|-------|------|--------------------|
| 1 | Lexical analysis | `compiler/<lang>/lexer.l` (Flex) | Tokens tab |
| 2 | Syntax analysis | `compiler/<lang>/parser.y` (Bison) | AST tab |
| 3 | Semantic analysis | `common/semantic.c`, `common/symbol_table.c` | Symbol table tab, semantic errors |
| 4 | Intermediate code | `common/tac.c` | TAC tab (three-address code) |
| 5 | Optimization | `common/optimizer.c` | Optimized tab |
| 6 | Code generation | `common/codegen.c` | Target code tab (register machine assembly) |


## Team split (3 members)

| Member | Part |
|---|---|
| 1 | Frontend, C , Common(ast.c,ast.h.symbol_table.c,symbol_table.h)|
| 2 | Cpp , Common(semantic.c,semantic.h,tac.c,tac.h,optimizer.c,optimizer.h,codegen.c,codegen.h,error.c,error.h,main.c)|
| 3 | Backend, Java|
