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
set "out=%here%build\play"
for /f "tokens=1,*" %%a in ("%*") do (
  set "game=%%a"
  set rest=%%b
)
rem  CMake knows which games there are. It is asked when it was not yet, or the game is new to it.
call :find
if not defined folder (
  cmake -S "%here%." -B "%out%" || exit /b 1
  call :find
)
if not defined folder goto none
cmake --build "%out%" --config Release --target %game% --parallel -- -v:q -nologo || exit /b 1
"%out%\%folder%\Release\%game%.exe" %rest%
exit /b %errorlevel%

:none
echo There is no game called %game% here. There are:
for %%f in ("%out%\games\*-ship.vcxproj" "%out%\examples\*-ship.vcxproj") do call :name "%%~nf"
exit /b 1

:name
set "each=%~1"
echo   %each:~0,-5%
exit /b 0

:find
set "folder="
for %%d in (games examples) do if exist "%out%\%%d\%game%-ship.vcxproj" set "folder=%%d"
exit /b 0
