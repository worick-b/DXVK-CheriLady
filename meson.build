project('dxvk', ['c', 'cpp'], version : 'v1.14.1', meson_version : '>= 0.58', default_options : [ 'cpp_std=c++17', 'b_vscrt=static_from_buildtype' ])

cpu_family = target_machine.cpu_family()
platform   = target_machine.system()
fs = import('fs')

cpp = meson.get_compiler('cpp')
cc = meson.get_compiler('c')
dxvk_is_msvc = cpp.get_argument_syntax() == 'msvc'

simd_arch = get_option('cpu_arch')

compiler_args = [
  '-mfpmath=sse',
  '-Wimplicit-fallthrough',
  # gcc
  '-Wno-missing-field-initializers',
  '-Wno-unused-parameter',
  '-Wno-misleading-indentation',
  '-Wno-cast-function-type', # Needed for GetProcAddress.
  # clang
  '-Wno-unused-private-field',
  '-Wno-microsoft-exception-spec',
  '-Wno-extern-c-compat',
  '-Wno-unused-const-variable',
  '-Wno-missing-braces',
]

if simd_arch == 'avx'
  # 3º: x64 avx + x86 sse4.2 (ambos com -mpopcnt)
  compiler_args += [
    '-mpopcnt',
    '-fno-math-errno',
    '-fno-trapping-math',
  ]
  if cpu_family == 'x86_64'
    compiler_args += [ '-mavx' ]
  elif cpu_family == 'x86'
    compiler_args += [
      '-msse4.2',
      '-mincoming-stack-boundary=2',
      '-mstackrealign',
    ]
  endif
elif simd_arch == 'sse4.2'
  # 2º: x64 + x86 sse4.2 (ambos com -mpopcnt)
  compiler_args += [
    '-mpopcnt',
    '-fno-math-errno',
    '-fno-trapping-math',
    '-msse4.2',
  ]
  if cpu_family == 'x86'
    compiler_args += [
      '-mincoming-stack-boundary=2',
      '-mstackrealign',
    ]
  endif
else
  # 1º: x64 + x86 sse2 (sem -mpopcnt - padrão original / Winlator)
  compiler_args += [
    '-msse',
    '-msse2',
  ]
endif

link_args = []

if get_option('build_id')
  link_args += [
    '-Wl,--build-id',
  ]
endif

dxvk_include_dirs = ['./include']
if fs.is_dir('./include/vulkan/include')
  dxvk_include_dirs += ['./include/vulkan/include']
elif not cpp.check_header('vulkan/vulkan.h')
  error('Missing Vulkan-Headers')
endif
if fs.is_dir('./include/spirv/include')
  dxvk_include_dirs += ['./include/spirv/include']
elif not cpp.check_header('spirv/unified1/spirv.hpp')
  error('Missing SPIRV-Headers')
endif
if fs.is_dir('./src/worickb/KiraThorneUI/include')
  dxvk_include_dirs += ['./src/worickb/KiraThorneUI/include']
endif

if platform == 'windows'
  compiler_args += [
    '-DNOMINMAX',
    '-D_WIN32_WINNT=0xa00',
  ]

  if not dxvk_is_msvc
    link_args += [
      '-static',
      '-static-libgcc',
      '-static-libstdc++',
      # We need to set the section alignment for debug symbols to
      # work properly as well as avoiding a memcpy from the Wine loader.
      '-Wl,--file-alignment=4096',
    ]

    if simd_arch != 'sse2'
      compiler_args += [
        '-pipe',
        '-ffunction-sections',
        '-fdata-sections',
      ]
      link_args += [
        '-Wl,--gc-sections',
      ]
    endif

    # Wine's built-in back traces only work with dwarf4 symbols
    if get_option('debug')
      compiler_args += [
        '-gdwarf-4',
      ]
    else
      link_args += [
        '-Wl,-s',
      ]
    endif

    if cpu_family == 'x86'
      # Enable stdcall fixup on 32-bit
      link_args += [
        '-Wl,--enable-stdcall-fixup',
        '-Wl,--kill-at',
      ]
      if simd_arch == 'sse2'
        # Fix stack alignment issues with mingw on 32-bit (Winlator/original)
        compiler_args += [
          '-mpreferred-stack-boundary=2'
        ]
      endif
    endif
  else
    # setup file alignment + enable PDB output for MSVC builds
    # PDBs are useful for Windows consumers of DXVK
    compiler_args += [
      '/Z7'
    ]
    link_args += [
      '/FILEALIGN:4096',
      '/DEBUG:FULL'
    ]
  endif

  lib_d3d9          = cpp.find_library('d3d9')
  lib_d3d11         = cpp.find_library('d3d11')
  lib_dxgi          = cpp.find_library('dxgi')
  lib_pdh           = cpp.find_library('pdh')
  lib_winmm         = cpp.find_library('winmm')
  lib_gdi32         = cpp.find_library('gdi32')
  lib_ole32         = cpp.find_library('ole32')
  lib_windowscodecs = cpp.find_library('windowscodecs')

  if dxvk_is_msvc
    res_ext = '.res'
    wrc = find_program('rc')
    wrc_generator = generator(wrc,
      output    : [ '@BASENAME@' + res_ext ],
      arguments : [ '/fo', '@OUTPUT@', '@INPUT@' ],
    )
  else
    res_ext = '.o'
    wrc = find_program('windres')
    wrc_generator = generator(wrc,
      output    : [ '@BASENAME@' + res_ext ],
      arguments : [ '-i', '@INPUT@', '-o', '@OUTPUT@' ],
    )
  endif

  compiler_args += ['-DDXVK_WSI_WIN32']
endif

dxvk_include_path = include_directories(dxvk_include_dirs)

add_project_arguments(cpp.get_supported_arguments(compiler_args), language: 'cpp')
add_project_arguments(cc.get_supported_arguments(compiler_args), language: 'c')
add_project_link_arguments(cpp.get_supported_link_arguments(link_args), language: 'cpp')
add_project_link_arguments(cc.get_supported_link_arguments(link_args), language: 'c')

exe_ext = ''
dll_ext = ''
def_spec_ext = '.def'

glsl_compiler = find_program('glslang', 'glslangValidator')
glsl_args = [
  '-V',
  '--quiet',
  '--vn', '@BASENAME@',
  '@INPUT@',
  '-o', '@OUTPUT@',
]
glsl_generator = generator(
  glsl_compiler,
  output    : [ '@BASENAME@.h' ],
  arguments : glsl_args,
)

dxvk_version = vcs_tag(
  command: ['git', 'describe', '--dirty=+'],
  input:  'version.h.in',
  output: 'version.h',
)

if platform != 'windows'
  error('Non-Windows platforms not supported... yet.')
endif

subdir('src')
