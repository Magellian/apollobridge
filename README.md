# ApolloBridge — Studio One VST3 Plugin

Minimal proof-of-concept VST3 plugin that bridges Apollo (WS-4) into Studio One via LAN TCP commands, using the PreSonus Plug-In Extensions SDK.

## Build Requirements

- CMake 3.16+
- C++17 compiler
- VST3 SDK (cloned in `vst3sdk/`)
- PreSonus Plug-In Extensions (included in `presonus-extensions/`)

## Build

```bash
cmake -B build
cmake --build build --config Release
```

The plugin binary will be at `build/Release/ApolloBridge.vst3`
