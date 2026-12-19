# SequenceTree is built from C++20 named modules, and CMake can order a module build only with a
# compiler whose dependency scanner it supports: LLVM Clang 19 or later (the first to accept
# -fmodules-reduced-bmi, which the targets use), GCC 14 or later, or MSVC.
# Apple's clang is not one of them and Xcode ships no clang-scan-deps, so on macOS the project is
# compiled with upstream LLVM. The root CMakeLists.txt uses this file unless another toolchain file
# is given. LLVM_ROOT points at a different LLVM install than Homebrew's.
#
# The plugin is compiled against LLVM's own C++ library headers and still runs against the C++
# library macOS ships (/usr/lib/libc++.1.dylib). The headers mark what each macOS release's library
# has, so naming something the deployment target's library lacks fails to compile, never at run
# time. LLVM also brings the std module's source, which the SDK does not;
# CMAKE_CXX_STDLIB_MODULES_JSON names the file that says where it is, and the root CMakeLists.txt
# builds the module from it.
#
# The linker is the system's, named outright so that no other ld on PATH is picked up. The archiver
# is LLVM's, named outright too: a Release build links with LTO, and an archive of LLVM bitcode
# written by another ar on PATH (a GNU ar writes a symbol table the system linker cannot read) fails
# to link.

if(NOT DEFINED LLVM_ROOT)
    set(LLVM_ROOT /opt/homebrew/opt/llvm)
endif()

set(CMAKE_C_COMPILER      ${LLVM_ROOT}/bin/clang)
set(CMAKE_CXX_COMPILER    ${LLVM_ROOT}/bin/clang++)
set(CMAKE_OBJC_COMPILER   ${LLVM_ROOT}/bin/clang)
set(CMAKE_OBJCXX_COMPILER ${LLVM_ROOT}/bin/clang++)

set(CMAKE_AR     ${LLVM_ROOT}/bin/llvm-ar     CACHE FILEPATH "Archiver for the LLVM bitcode a Release build makes" FORCE)
set(CMAKE_RANLIB ${LLVM_ROOT}/bin/llvm-ranlib CACHE FILEPATH "Index writer for those archives" FORCE)

execute_process(COMMAND xcrun --show-sdk-path OUTPUT_VARIABLE sdk_path OUTPUT_STRIP_TRAILING_WHITESPACE)
set(CMAKE_OSX_SYSROOT ${sdk_path} CACHE PATH "macOS SDK the plugin is built against")

set(CMAKE_CXX_STDLIB_MODULES_JSON ${LLVM_ROOT}/lib/c++/libc++.modules.json)

set(CMAKE_EXE_LINKER_FLAGS_INIT    "--ld-path=/usr/bin/ld")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "--ld-path=/usr/bin/ld")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "--ld-path=/usr/bin/ld")
