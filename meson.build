project(
  'tachidoku',
  ['c', 'cpp'],
  version: '0.1.0',
  meson_version: '>=1.1.0',
  default_options: [
    'cpp_std=c++23',
    'c_std=c11',
    'warning_level=3',
    'werror=false',
    'buildtype=debug',
  ],
)

cpp_compiler = meson.get_compiler('cpp')

extra_warnings = [
  '-Wconversion',
  '-Wshadow',
  '-Wnon-virtual-dtor',
  '-Wold-style-cast',
  '-Wcast-align',
  '-Wnull-dereference',
  '-Wno-interference-size',
  '-Wsign-conversion',
  '-Wdouble-promotion',
  '-Wswitch',
]

add_project_arguments(
  cpp_compiler.get_supported_arguments(extra_warnings),
  language: 'cpp',
)

enchantum_dep = declare_dependency(
  include_directories: include_directories(
    'third_party/enchantum/include',
    is_system: true,
  ),
)

glaze_dep = declare_dependency(
  include_directories: include_directories(
    'third_party/glaze/include',
    is_system: true,
  ),
)

nanobench_dep = declare_dependency(
  include_directories: include_directories(
    'third_party/nanobench/include',
    is_system: true,
  ),
)

libdeflate_sources = files(
  'third_party/libdeflate/lib/adler32.c',
  'third_party/libdeflate/lib/crc32.c',
  'third_party/libdeflate/lib/deflate_compress.c',
  'third_party/libdeflate/lib/deflate_decompress.c',
  'third_party/libdeflate/lib/gzip_compress.c',
  'third_party/libdeflate/lib/gzip_decompress.c',
  'third_party/libdeflate/lib/utils.c',
  'third_party/libdeflate/lib/zlib_compress.c',
  'third_party/libdeflate/lib/zlib_decompress.c',
  'third_party/libdeflate/lib/arm/cpu_features.c',
  'third_party/libdeflate/lib/x86/cpu_features.c',
)

# Compile libdeflate with -O3 even in debug builds so decompression is never sluggish
libdeflate_lib = static_library(
  'deflate_vendored',
  libdeflate_sources,
  include_directories: [
    include_directories('third_party/libdeflate'),
    include_directories('third_party/libdeflate/lib'),
  ],
  c_args: ['-O3', '-fvisibility=hidden'],
  override_options: ['warning_level=0'],
)

libdeflate_dep = declare_dependency(
  link_with: libdeflate_lib,
  include_directories: include_directories(
    'third_party/libdeflate',
    is_system: true,
  ),
)

version_conf = configuration_data()
version_conf.set('TACHIDOKU_VERSION', meson.project_version())
version_parts = meson.project_version().split('.')
version_conf.set('TACHIDOKU_VERSION_MAJOR', version_parts[0])
version_conf.set('TACHIDOKU_VERSION_MINOR', version_parts[1])
version_conf.set('TACHIDOKU_VERSION_PATCH', version_parts[2])

version_h = configure_file(
  input: 'include/version.hpp.in',
  output: 'version.hpp',
  configuration: version_conf,
)

inc = include_directories('include', '.')

src_files = files(
  'src/main.cpp',
  'src/cli/options.cpp',
  'src/cli/output.cpp',
  'src/cli/runner.cpp',
  'src/pipeline/convert.cpp',
  'src/core/mapped_file.cpp',
  'src/core/gunzip.cpp',
  'src/pb/wire.cpp',
  'src/pb/dump.cpp',
  'src/formats/mihon/backup.cpp',
  'src/formats/mihon/to_ir.cpp',
  'src/formats/aidoku/from_ir.cpp',
  'src/transform/source_registry.cpp',
  'src/transform/normalize.cpp',
)

executable(
  'tachidoku',
  src_files,
  include_directories: inc,
  dependencies: [
    enchantum_dep,
    glaze_dep,
    libdeflate_dep,
  ],
  install: true,
)

pb_test = executable(
  'pb_wire_test',
  files('tests/pb_wire_test.cpp', 'src/pb/wire.cpp'),
  include_directories: inc,
)
test('pb_wire', pb_test)

mihon_test = executable(
  'mihon_backup_test',
  files('tests/mihon_backup_test.cpp', 'src/formats/mihon/backup.cpp', 'src/pb/wire.cpp'),
  include_directories: inc,
)
test('mihon_backup', mihon_test)

mapped_file_test = executable(
  'mapped_file_test',
  files('tests/mapped_file_test.cpp', 'src/core/mapped_file.cpp'),
  include_directories: inc,
)
test('mapped_file', mapped_file_test)

gunzip_test = executable(
  'gunzip_test',
  files('tests/gunzip_test.cpp', 'src/core/gunzip.cpp'),
  include_directories: inc,
  dependencies: [libdeflate_dep],
)
test('gunzip', gunzip_test)

to_ir_test = executable(
  'to_ir_test',
  files('tests/to_ir_test.cpp', 'src/formats/mihon/to_ir.cpp'),
  include_directories: inc,
)
test('to_ir', to_ir_test)

core_time_test = executable(
  'core_time_test',
  files('tests/core_time_test.cpp'),
  include_directories: inc,
)
test('core_time', core_time_test)

aidoku_backup_test = executable(
  'aidoku_backup_test',
  files('tests/aidoku_backup_test.cpp'),
  include_directories: inc,
  dependencies: [glaze_dep],
)
test('aidoku_backup', aidoku_backup_test)

aidoku_from_ir_test = executable(
  'aidoku_from_ir_test',
  files('tests/aidoku_from_ir_test.cpp', 'src/formats/aidoku/from_ir.cpp'),
  include_directories: inc,
  dependencies: [glaze_dep],
)
test('aidoku_from_ir', aidoku_from_ir_test)

source_registry_test = executable(
  'source_registry_test',
  files(
    'tests/source_registry_test.cpp',
    'src/transform/source_registry.cpp',
    'src/transform/normalize.cpp',
    'src/formats/aidoku/from_ir.cpp',
  ),
  include_directories: inc,
  dependencies: [glaze_dep],
)
test('source_registry', source_registry_test)

cli_test = executable(
  'cli_test',
  files(
    'tests/cli_test.cpp',
    'src/cli/options.cpp',
    'src/cli/output.cpp',
    'src/cli/runner.cpp',
    'src/pipeline/convert.cpp',
    'src/core/mapped_file.cpp',
    'src/core/gunzip.cpp',
    'src/pb/wire.cpp',
    'src/pb/dump.cpp',
    'src/formats/mihon/backup.cpp',
    'src/formats/mihon/to_ir.cpp',
    'src/formats/aidoku/from_ir.cpp',
    'src/transform/source_registry.cpp',
    'src/transform/normalize.cpp',
  ),
  include_directories: inc,
  dependencies: [
    enchantum_dep,
    glaze_dep,
    libdeflate_dep,
  ],
)
test('cli', cli_test)

e2e_test = executable(
  'e2e_test',
  files(
    'tests/e2e_test.cpp',
    'src/cli/options.cpp',
    'src/cli/output.cpp',
    'src/cli/runner.cpp',
    'src/pipeline/convert.cpp',
    'src/core/mapped_file.cpp',
    'src/core/gunzip.cpp',
    'src/pb/wire.cpp',
    'src/pb/dump.cpp',
    'src/formats/mihon/backup.cpp',
    'src/formats/mihon/to_ir.cpp',
    'src/formats/aidoku/from_ir.cpp',
    'src/transform/source_registry.cpp',
    'src/transform/normalize.cpp',
  ),
  include_directories: inc,
  dependencies: [
    enchantum_dep,
    glaze_dep,
    libdeflate_dep,
  ],
)
test('e2e', e2e_test)

if get_option('fuzzing')
  fuzz_flags = ['-fsanitize=fuzzer']
  executable(
    'fuzz_mihon_backup',
    files(
      'tests/fuzz/fuzz_mihon_backup.cpp',
      'src/formats/mihon/backup.cpp',
      'src/pb/wire.cpp',
    ),
    include_directories: inc,
    cpp_args: fuzz_flags,
    link_args: fuzz_flags,
  )

  executable(
    'fuzz_gunzip',
    files(
      'tests/fuzz/fuzz_gunzip.cpp',
      'src/core/gunzip.cpp',
    ),
    include_directories: inc,
    dependencies: [libdeflate_dep],
    cpp_args: fuzz_flags,
    link_args: fuzz_flags,
  )

  executable(
    'fuzz_pipeline',
    files(
      'tests/fuzz/fuzz_pipeline.cpp',
      'src/pipeline/convert.cpp',
      'src/formats/mihon/backup.cpp',
      'src/formats/mihon/to_ir.cpp',
      'src/formats/aidoku/from_ir.cpp',
      'src/transform/source_registry.cpp',
      'src/transform/normalize.cpp',
      'src/pb/wire.cpp',
    ),
    include_directories: inc,
    dependencies: [glaze_dep],
    cpp_args: fuzz_flags,
    link_args: fuzz_flags,
  )

  executable(
    'fuzz_pb_dump',
    files(
      'tests/fuzz/fuzz_pb_dump.cpp',
      'src/pb/dump.cpp',
      'src/pb/wire.cpp',
    ),
    include_directories: inc,
    cpp_args: fuzz_flags,
    link_args: fuzz_flags,
  )
endif

if get_option('build_bench')
  bench_sources = files(
    'bench/benchmark.cpp',
    'src/pipeline/convert.cpp',
    'src/core/mapped_file.cpp',
    'src/core/gunzip.cpp',
    'src/pb/wire.cpp',
    'src/formats/mihon/backup.cpp',
    'src/formats/mihon/to_ir.cpp',
    'src/formats/aidoku/from_ir.cpp',
    'src/transform/source_registry.cpp',
    'src/transform/normalize.cpp',
  )
  bench_deps = [glaze_dep, libdeflate_dep, nanobench_dep]
  bench_cpp_args = []

  protoc_prog = find_program('protoc', required: false)
  protobuf_dep = dependency('protobuf', required: false)
  if protoc_prog.found() and protobuf_dep.found()
    protoc_gen = generator(
      protoc_prog,
      output: ['@BASENAME@.pb.cc', '@BASENAME@.pb.h'],
      arguments: ['--proto_path=@CURRENT_SOURCE_DIR@/bench', '--cpp_out=@BUILD_DIR@', '@INPUT@'],
    )
    bench_sources += protoc_gen.process('bench/mihon.proto')
    bench_deps += protobuf_dep
    bench_cpp_args += ['-DTACHIDOKU_BENCH_PROTOBUF']
  endif

  executable(
    'tachidoku_bench',
    bench_sources,
    include_directories: inc,
    dependencies: bench_deps,
    cpp_args: bench_cpp_args,
  )
endif
