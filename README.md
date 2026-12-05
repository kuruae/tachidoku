# tachidoku

Convert [Mihon](https://github.com/mihonapp/mihon) / Tachiyomi backups (`.tachibk`)
into [Aidoku](https://github.com/Aidoku/Aidoku) backups (`.aib`), from the command line.

## What gets converted

| Mihon / Tachiyomi            | Aidoku            | Notes                                                              |
|------------------------------|-------------------|--------------------------------------------------------------------|
| Library (favorites)          | Library and Manga | Details and covers. Unmapped sources use `"unmapped"` as source ID |
| Categories                   | Categories        | Category names and manga associations                              |
| Chapters                     | Chapters          | Chapter numbers, scanlators, dates, and read flags                 |
| Reading history              | History           | Read history with timestamps                                       |
| Tracking (AniList, MAL, ...) | TrackItems        | Tracked items, scores, and status                                  |
| Viewer mode                  | Manga viewer      | Webtoon (vertical) vs standard manga reading mode                  |
| Extension preferences, repos | not converted     | Client-specific settings (not read)                                |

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

# Drop unmapped sources instead of assigning fallback
tachidoku convert <input.tachibk> <output.aib> --skip-unmapped

# Disable heuristic viewer mode and NSFW rating inference
tachidoku convert <input.tachibk> <output.aib> --no-infer

# Dump raw Protobuf wire structure to stderr (debugging)
tachidoku dump <input.tachibk>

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

See [`LICENSE`](LICENSE.md).  
Third-party code is listed in [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
