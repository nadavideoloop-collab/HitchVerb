#!/bin/sh
# HitchVerb - macOS build (Xcode + CMake required)
set -e
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release --target HitchVerb_VST3 HitchVerb_AU HitchVerb_Standalone
codesign --force --deep -s - build/HitchVerb_artefacts/Release/VST3/HitchVerb.vst3
codesign --force --deep -s - build/HitchVerb_artefacts/Release/AU/HitchVerb.component
cp -R build/HitchVerb_artefacts/Release/VST3/HitchVerb.vst3 ~/Library/Audio/Plug-Ins/VST3/
cp -R build/HitchVerb_artefacts/Release/AU/HitchVerb.component ~/Library/Audio/Plug-Ins/Components/
echo "Installed to ~/Library/Audio/Plug-Ins (VST3 + AU)"
