@echo off
rem ============================================================
rem  build.bat - builds the Java compiler on Windows.
rem  Result: build\java_compiler.exe
rem  Needs: flex, bison, gcc  (see "Windows installation" in README.md)
rem ============================================================
setlocal
cd /d "%~dp0"

for %%T in (flex bison gcc) do (
    where %%T >nul 2>nul
    if errorlevel 1 (
        echo ERROR: %%T was not found. Install the tools first - see "Windows installation" in README.md.
        exit /b 1
    )
)

if not exist build mkdir build

echo [1/3] bison: parser.y  -^>  build\parser.tab.c / parser.tab.h
bison -d -o build\parser.tab.c parser.y
if errorlevel 1 exit /b 1

echo [2/3] flex: lexer.l  -^>  build\lex.yy.c
flex -o build\lex.yy.c lexer.l
if errorlevel 1 exit /b 1

echo [3/3] gcc: compiling and linking
gcc -w -I..\common -Ibuild -o build\java_compiler.exe ^
    ..\common\main.c ..\common\ast.c ..\common\error.c ..\common\symbol_table.c ^
    ..\common\semantic.c ..\common\tac.c ..\common\optimizer.c ..\common\codegen.c ^
    build\parser.tab.c build\lex.yy.c
if errorlevel 1 exit /b 1

echo.
echo Built: %~dp0build\java_compiler.exe
exit /b 0