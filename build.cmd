@echo off
setlocal
cd /d "%~dp0"
if "%BOOST_ROOT%"=="" (echo Set BOOST_ROOT to the extracted boost_1_87_0 directory. & exit /b 1)
if not exist "%BOOST_ROOT%\boost\multiprecision\cpp_bin_float.hpp" exit /b 1
if not exist build mkdir build
if not exist build\.gdignore type nul >build\.gdignore
if not exist bin mkdir bin
set FLAGS=/nologo /std:c++20 /O2 /EHsc /MT /bigobj /utf-8 /I"%BOOST_ROOT%" /Ithird_party /Isrc
cl %FLAGS% /LD src\extension.cpp /Fobuild\extension.obj /Febin\wave.dll /link /IMPLIB:build\wave.lib || exit /b 1
if /I "%~1"=="--library-only" exit /b 0
cl %FLAGS% tests\physics.cpp /Fobuild\physics.obj /Febuild\physics.exe || exit /b 1
build\physics.exe
