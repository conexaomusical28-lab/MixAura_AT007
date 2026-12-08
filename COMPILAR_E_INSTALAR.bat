@echo off
REM MIX AURA AUTO TUNE - compila (VST3 + testes), roda os testes de audio e instala o VST3
cd /d "%~dp0"
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto erro
cmake --build build --config Release || goto erro
ctest --test-dir build -C Release --output-on-failure
for /r build %%d in (*.vst3) do if exist "%%d\Contents" (
  echo Copiando "%%d" para %CommonProgramFiles%\VST3
  xcopy /E /I /Y "%%d" "%CommonProgramFiles%\VST3\%%~nxd\" || goto erro
)
echo.
echo Pronto! Abra o FL Studio e faca "Find installed plugins".
pause
exit /b 0
:erro
echo Ocorreu um erro. Execute como Administrador e verifique Visual Studio 2022, CMake e Git instalados.
pause
exit /b 1
