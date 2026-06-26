# WARYA | Mixing & Mastering Suite

VST3 + Standalone audio plugin built with JUCE 7.

## Features

- 3-Band EQ (Lo / Mid / Hi shelf+peak, per-band bypass)
- Dynamic Compressor (Threshold / Ratio / Attack / Release)
- Stereo Widener (M/S processing) + Exciter + Drive saturation
- Master Gain
- Brickwall Limiter (Threshold / Ceiling / Release + Bypass)
- TPDF Dither
- Real-time FFT Spectrum Analyzer
- Input + Output RMS & Peak meters
- 8 factory presets

## Build via GitHub Actions (recommended)

1. Push this repo to GitHub
2. Go to the **Actions** tab — the workflow runs automatically
3. Download the `WARYA-VST3-Windows` artifact from the run
4. Extract `WARYA.vst3` to `C:\Program Files\Common Files\VST3\`
5. Re-scan plugins in your DAW

## Local build (Windows)

Requirements: CMake ≥ 3.22, Visual Studio 2022.

```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Output: `build/WARYA_artefacts/Release/VST3/WARYA.vst3`

## License

© 2026 kamy. All rights reserved.
