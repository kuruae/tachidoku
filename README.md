# tachidoku

`tachidoku` converts tachiyomi/mihon backups to aidoku backups.

This tool is a toy project I started because I recently switched to Apple and needed an excuse to practice modern C++26 features, and why not learn protobuf, even if existing backup inspection and conversion solutions already exist.

## Build

Building requires Meson, Ninja, and a C++23-compliant compiler.

```bash
meson setup build
meson compile -C build
```

## Usage

```bash
# Show help and usage options
./build/tachidoku -h

./build/tachidoku <input.tachibk> <output.aib>
```
