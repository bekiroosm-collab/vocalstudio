# BEKIROMEN Vocal Studio — 0.1 prototype
Windows x64 VST3 source, JUCE 8.0.6. Seven original sound profiles, not official artist presets.

## Build without installing Visual Studio locally
Create a GitHub repository, upload all files including `.github/workflows/build.yml`, enable Actions, run Windows VST3, download the artifact. Extract the entire .vst3 bundle into C:\Program Files\Common Files\VST3 and rescan in FL Studio Plugin Manager. If building locally: install Visual Studio C++ and CMake, run `cmake -S . -B build -A x64` then `cmake --build build --config Release`.

## Implemented
Profile-specific high-pass, broad tonal shaping, envelope compression, basic dynamic sibilance reduction, soft saturation, tempo-synced feedback delay, short doubling, reverb, dry/wet, output gain, DAW state recall and meter. Controls at 50% use profile defaults. Mix at 0% bypasses effects but not output gain.

## Limitations
Not compiled or audio-tested in this environment. No pitch correction, artist photos, standalone preset browser, automatic gain calibration, or dedicated live mode yet. EQ and dynamics are simplified DSP, not exact commercial plugin emulations. Test at low monitoring volume; check clipping, mono compatibility, sample rates and automation before production. No official endorsement. JUCE licensing applies; review before distributing commercially.
