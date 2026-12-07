@echo off
rem Needs Visual Studio 2022 Build Tools and cmake. Installs the VST3 to %COMMONPROGRAMFILES%\VST3 (run as administrator).
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
echo In FL Studio: Options > Manage plugins > Find plugins, then add The Mo-Town from the instrument list.
