@echo off
REM HitchVerb - Windows build (Visual Studio 2022 + CMake required)
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 || exit /b 1
cmake --build build --config Release --target HitchVerb_VST3 HitchVerb_Standalone --parallel || exit /b 1
echo.
echo Done: build\HitchVerb_artefacts\Release\VST3\HitchVerb.vst3
echo Copy it to C:\Program Files\Common Files\VST3\
pause
