@echo off
rem  play pong          build the game and play it
rem  play pong --help   what else it can do
rem  A game in games\CMakeLists.txt or examples\CMakeLists.txt is played by its name.
setlocal
if "%~1"=="" (
  echo play pong
  exit /b 1
)
set "here=%~dp0"
for /f "tokens=1,*" %%a in ("%*") do (
  set "game=%%a"
  set rest=%%b
)
if not exist "%here%build\play\CMakeFiles\generate.stamp" cmake -S "%here%." -B "%here%build\play" || exit /b 1
cmake --build "%here%build\play" --config Release --target %game% --parallel -- -v:q -nologo || exit /b 1
set "program=%here%build\play\games\Release\%game%.exe"
if not exist "%program%" set "program=%here%build\play\examples\Release\%game%.exe"
"%program%" %rest%
