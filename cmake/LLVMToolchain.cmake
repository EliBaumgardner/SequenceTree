# SequenceTree is built from C++20 named modules, and CMake can order a module build only with a
# compiler whose dependency scanner it supports: LLVM Clang 16 or later, GCC 14 or later, or MSVC.
# Apple's clang is not one of them and Xcode ships no clang-scan-deps, so on macOS the project is
# compiled with upstream LLVM. The root CMakeLists.txt uses this file unless another toolchain file
# is given. LLVM_ROOT points at a different LLVM install than Homebrew's.
#
# The plugin still runs against the C++ library macOS ships (/usr/lib/libc++.1.dylib), so it is
# compiled against that library's headers from the SDK, not against the newer ones LLVM brings. The
# linker is the system's, named outright so that no other ld on PATH is picked up.

if(NOT DEFINED LLVM_ROOT)
    set(LLVM_ROOT /opt/homebrew/opt/llvm)
endif()

set(CMAKE_C_COMPILER      ${LLVM_ROOT}/bin/clang)
set(CMAKE_CXX_COMPILER    ${LLVM_ROOT}/bin/clang++)
set(CMAKE_OBJC_COMPILER   ${LLVM_ROOT}/bin/clang)
set(CMAKE_OBJCXX_COMPILER ${LLVM_ROOT}/bin/clang++)

execute_process(COMMAND xcrun --show-sdk-path OUTPUT_VARIABLE sdk_path OUTPUT_STRIP_TRAILING_WHITESPACE)
set(CMAKE_OSX_SYSROOT ${sdk_path} CACHE PATH "macOS SDK the plugin is built against")

set(system_cxx_headers "-nostdinc++ -isystem ${sdk_path}/usr/include/c++/v1")

set(CMAKE_CXX_FLAGS_INIT    ${system_cxx_headers})
set(CMAKE_OBJCXX_FLAGS_INIT ${system_cxx_headers})

set(CMAKE_EXE_LINKER_FLAGS_INIT    "--ld-path=/usr/bin/ld")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "--ld-path=/usr/bin/ld")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "--ld-path=/usr/bin/ld")
