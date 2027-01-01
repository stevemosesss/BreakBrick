@echo off
setlocal EnableExtensions
set "ROOT=%~dp0"
set "JAVAC=E:\computer_major\java2\jdk17\bin\javac.exe"
if not exist "%JAVAC%" set "JAVAC=javac"
set "JAVA=E:\computer_major\java2\jdk17\bin\java.exe"
if not exist "%JAVA%" set "JAVA=java"

cd /d "%ROOT%"
if not exist out mkdir out
echo Compiling...
"%JAVAC%" -encoding UTF-8 -d out src\*.java
if errorlevel 1 (
  echo BUILD FAILED
  pause
  exit /b 1
)
copy /Y levels.txt out\levels.txt >nul 2>&1
cd /d "%ROOT%out"
echo Starting game...
"%JAVA%" -Dfile.encoding=UTF-8 BreakoutApp %*
