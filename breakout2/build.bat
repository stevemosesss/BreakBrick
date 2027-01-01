@echo off
chcp 65001 >nul
title 打砖块 流畅音效版 - 编译

set GCC=C:\MinGW64\bin\gcc.exe
if not exist "%GCC%" set GCC=gcc

echo 正在编译...
set SRC=main.c game.c config.c render.c audio.c
set LIB=-lgdi32 -lcomdlg32 -lwinmm

rem 水平版：鼠标只控制挡板 X（默认）
"%GCC%" -std=c11 -O2 -mwindows -Wall -Wextra ^
  %SRC% -o breakout.exe %LIB%
if errorlevel 1 goto fail

rem 2D 自由版：鼠标同时控制挡板 X + Y
"%GCC%" -std=c11 -O2 -mwindows -Wall -Wextra -DPADDLE_MODE_DEFAULT=1 ^
  %SRC% -o breakout_2d.exe %LIB%
if errorlevel 1 goto fail

echo [成功] 已生成两个版本：
echo   breakout.exe   鼠标控制水平（挡板固定底部）
echo   breakout_2d.exe 鼠标控制水平+竖直（自由移动）
echo.
echo 音效：碰撞/挡板/激光/拾取道具，游戏中按 N 开关。
echo 运行时请确保 levels.txt 与 exe 在同一目录。
echo 游戏中按 M 可随时切换两种控制模式。
pause
exit /b 0

:fail
echo.
echo [失败] 编译出错，请检查上面的错误信息。
pause
exit /b 1
