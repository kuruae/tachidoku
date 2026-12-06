# tachidoku

A fast, offline command-line tool to migrate your [Mihon](https://github.com/mihonapp/mihon) / Tachiyomi library (`.tachibk`) to [Aidoku](https://github.com/Aidoku/Aidoku) (`.aib`).

- **100% local & private**: Everything runs on your machine so your backup never leaves your computer.
- **Keeps your whole library**: Transfers favorites, categories, read chapters, reading history, viewer modes, and trackers (AniList, MAL, Kitsu, etc.). Extension preferences and repos are not transferred.
- **No lost manga/manhwa**: Titles from extensions that couldn't be matched on Aidoku yet are preserved by default so you can migrate them inside Aidoku later 

## Install

Download the latest archive for your platform from the [Releases](https://github.com/kuruae/tachidoku/releases) page, extract it, and run:

- **Linux (`x86_64`)**: `tachidoku-linux-x86_64.tar.gz` (static binary, no dependencies)
- **macOS (Apple Silicon)**: `tachidoku-macos-arm64.tar.gz`

```bash
tar -xzf tachidoku-*.tar.gz
./tachidoku convert my_backup.tachibk aidoku.aib
```

## Build

Requires [Meson](https://mesonbuild.com), Ninja and a C++23 compiler with
`<print>` and `std::expected` (GCC 14+ or Clang 18+ with a recent standard library).

Clone recursively to fetch vendored submodules (`third_party/glaze` and `third_party/libdeflate`):

```bash
git clone --recursive https://codeberg.org/kuru/tachidoku.git
cd tachidoku
```

If you already cloned without `--recursive`, initialize them with:

```bash
git submodule update --init --recursive
```

Then build with Meson:

```bash
meson setup build
meson compile -C build
meson test -C build      # run the test suite
```

## Usage

```bash
# Convert a backup (unmapped sources preserved under 'unmapped')
tachidoku convert <input.tachibk> <output.aib>

# Drop unmapped sources 
tachidoku convert <input.tachibk> <output.aib> --skip-unmapped

# Disable the inference of viewer mode and NSFW titles
tachidoku convert <input.tachibk> <output.aib> --no-infer

# Overwrite output file if it already exists
tachidoku convert <input.tachibk> <output.aib> --force

# Help and version
tachidoku --help
tachidoku convert --help
tachidoku dump --help
tachidoku --version
```

Example:
```bash
$ ./build/tachidoku convert mihon_backup.tachibk aidoku_backup.aib
Conversion completed successfully:
  Manga converted (mapped)   : 69
  Manga preserved (unmapped) : 46
  Total manga in backup      : 115
  Total chapters             : 17165
  Total history entries      : 10512
  Total categories           : 5
  Total sources              : 5
  Total trackings            : 7
```

Everything runs locally; nothing is uploaded. Backups can contain personal data, so be careful when sharing output files.

## How it works

```
.tachibk → gunzip → protobuf wire reader → Mihon model → IR → Normalize (source mapping) → Aidoku model → .aib
```

Each stage is a separate layer with its own tests, and the IR is
the only place that decouples the format models.

## Performance

In release (`-O3`) `nanobench` runs on a 2.25 MB decompressed backup (115 manga, 17,165 chapters), the hand-written `pb::decode` parser runs at **~709 MB/s** (`1.41 ns/B`), ~1.49x faster than standard `libprotobuf::ParseFromArray` (**475 MB/s**, `2.11 ns/B`) with roughly half the instructions per byte (`22.7` vs `44.4 ins/B`). See [`bench/benchmark.cpp`](bench/benchmark.cpp).

## Roadmap

- [ ] Bidirectional conversion: Convert Aidoku backups (`.aib`) back into Mihon backups (`.tachibk`).
- [ ] Additional backup formats: Support for other readers (e.g. Paperback, Suwayomi, Komga/Kavita).

## Why another converter?

Mostly as a learning project: modern C++ (`std::expected`, `std::span`, monadic operations, a hand-written zero-allocation protobuf reader instead of `protoc`-generated code). Also motivated by moving away from Android (I miss Mihon everyday). 
If you just want an existing web/GUI tool, also look at [Tenkan](https://github.com/kingbri1/Tenkan) or [Chococornet](https://chococornet.moe/convert) (from whom the source tables were adapted).

## License

See [`LICENSE`](LICENSE).  
Third-party code is listed in [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
