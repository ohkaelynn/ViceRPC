cmake_minimum_required(VERSION 3.21)
project(ViceRPC LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "ViceRPC targets Windows x64 (use cmake/mingw-w64-x86_64.cmake to cross-compile from Linux).")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "ViceRPC requires a 64-bit (x64) target.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Static CRT on MSVC so ViceRPC.asi has zero VC++ Redistributable runtime dependencies.
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(VICEHOOK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/vicehook" CACHE PATH "Path to ViceHook repository or SDK root")
set(VICEHOOK_INC_DIR "${VICEHOOK_DIR}/sdk/inc")
if(NOT EXISTS "${VICEHOOK_INC_DIR}/main.h")
  message(FATAL_ERROR "ViceHook SDK headers not found at ${VICEHOOK_INC_DIR}. Clone https://github.com/0x000NULL/vicehook into third_party/vicehook.")
endif()

# Locate prebuilt ViceHook.lib or generate an import library from cmake/ViceHook.def.
set(VICEHOOK_LIB "" CACHE FILEPATH "Optional path to prebuilt ViceHook.lib")
if(NOT VICEHOOK_LIB AND EXISTS "${VICEHOOK_DIR}/sdk/lib/ViceHook.lib")
  set(VICEHOOK_LIB "${VICEHOOK_DIR}/sdk/lib/ViceHook.lib")
endif()

if(VICEHOOK_LIB)
  set(VICEHOOK_IMPORT_LIB "${VICEHOOK_LIB}")
else()
  set(VICEHOOK_DEF "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ViceHook.def")
  if(MSVC)
    set(VICEHOOK_IMPORT_LIB "${CMAKE_CURRENT_BINARY_DIR}/ViceHook.lib")
    get_filename_component(_msvc_bin_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    find_program(MSVC_LIB_TOOL NAMES lib lib.exe HINTS "${_msvc_bin_dir}" REQUIRED)
    add_custom_command(
      OUTPUT "${VICEHOOK_IMPORT_LIB}"
      COMMAND "${MSVC_LIB_TOOL}" /NOLOGO /MACHINE:X64 "/DEF:${VICEHOOK_DEF}" "/OUT:${VICEHOOK_IMPORT_LIB}"
      DEPENDS "${VICEHOOK_DEF}"
      COMMENT "Generating ViceHook.lib import library from ViceHook.def"
    )
  elseif(MINGW)
    set(VICEHOOK_IMPORT_LIB "${CMAKE_CURRENT_BINARY_DIR}/libViceHook.a")
    if(NOT CMAKE_DLLTOOL)
      find_program(CMAKE_DLLTOOL x86_64-w64-mingw32-dlltool dlltool REQUIRED)
    endif()
    add_custom_command(
      OUTPUT "${VICEHOOK_IMPORT_LIB}"
      COMMAND "${CMAKE_DLLTOOL}" -d "${VICEHOOK_DEF}" -l "${VICEHOOK_IMPORT_LIB}" -D ViceHook.dll
      DEPENDS "${VICEHOOK_DEF}"
      COMMENT "Generating libViceHook.a import library from ViceHook.def"
    )
  else()
    message(FATAL_ERROR "Unsupported compiler for generating ViceHook import library; provide -DVICEHOOK_LIB=<path>.")
  endif()
  add_custom_target(vicehook_implib DEPENDS "${VICEHOOK_IMPORT_LIB}")
endif()

add_library(ViceRPC SHARED
  src/dllmain.cpp
  src/config.cpp
  src/logger.cpp
  src/gta6_vehicle_data.cpp
  src/gta6_world_data.cpp
  src/lookup_tables.cpp
  src/presence_formatter.cpp
  src/discord_ipc.cpp
  src/game_reader.cpp
)

if(TARGET vicehook_implib)
  add_dependencies(ViceRPC vicehook_implib)
endif()

set_target_properties(ViceRPC PROPERTIES
  PREFIX ""
  OUTPUT_NAME "ViceRPC"
  SUFFIX ".asi"
)

target_include_directories(ViceRPC PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${VICEHOOK_INC_DIR}"
)

target_compile_definitions(ViceRPC PRIVATE
  NOMINMAX
  WIN32_LEAN_AND_MEAN
  _CRT_SECURE_NO_WARNINGS
)

target_link_libraries(ViceRPC PRIVATE
  "${VICEHOOK_IMPORT_LIB}"
  kernel32
)

if(MSVC)
  target_compile_options(ViceRPC PRIVATE /W4 /bigobj /utf-8)
  target_link_options(ViceRPC PRIVATE /PDBALTPATH:%_PDB%)
elseif(MINGW)
  target_compile_options(ViceRPC PRIVATE -Wall -Wextra)
  target_link_options(ViceRPC PRIVATE -static -static-libgcc -static-libstdc++)
endif()

option(VICERPC_BUILD_TESTS "Build standalone ViceRPC unit/IPC tests" ON)
if(VICERPC_BUILD_TESTS)
  add_executable(ViceRPC_tests
    tests/vicerpc_tests.cpp
    src/config.cpp
    src/logger.cpp
    src/gta6_vehicle_data.cpp
    src/gta6_world_data.cpp
    src/lookup_tables.cpp
    src/presence_formatter.cpp
    src/discord_ipc.cpp
  )
  target_include_directories(ViceRPC_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_compile_definitions(ViceRPC_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
  target_link_libraries(ViceRPC_tests PRIVATE kernel32)
  if(MSVC)
    target_compile_options(ViceRPC_tests PRIVATE /W4 /utf-8)
    target_link_options(ViceRPC_tests PRIVATE /PDBALTPATH:%_PDB%)
  elseif(MINGW)
    target_compile_options(ViceRPC_tests PRIVATE -Wall -Wextra)
    target_link_options(ViceRPC_tests PRIVATE -static -static-libgcc -static-libstdc++)
  endif()
endif()
