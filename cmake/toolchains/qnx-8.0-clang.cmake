# Cross-compiles for QNX SDP 8.0 aarch64le with LLVM clang instead of the SDP's
# gcc. The SDP's compilers are x86-64 Linux binaries (they run under Rosetta in
# the Apple Silicon build VM and compile slowly); clang on any host can target
# the SDP's sysroot directly. Only compilation and archiving happen here: the
# SDP's linker is a Linux binary, so link executables in the qnx805-build
# container (scripts/webgpu/build-testapp.sh does that).
#
#   cmake -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/qnx-8.0-clang.cmake \
#         -DRNQNX_LLVM_BIN=/opt/homebrew/opt/llvm/bin \
#         -DRNQNX_QNX_TARGET=<sdp>/target/qnx ...
#
# RNQNX_LLVM_BIN needs clang, clang++, llvm-ar and llvm-ranlib (LLVM 19 or newer).
# Not a replacement for qnx-8.0.cmake: that file stays the toolchain for
# everything that links.
set(CMAKE_SYSTEM_NAME QNX)
set(CMAKE_SYSTEM_VERSION 8.0)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

foreach(_var RNQNX_LLVM_BIN RNQNX_QNX_TARGET)
  if(NOT DEFINED ${_var} AND DEFINED ENV{${_var}})
    set(${_var} "$ENV{${_var}}")
  endif()
  if(NOT ${_var})
    message(FATAL_ERROR "${_var} is not set (cache variable or environment).")
  endif()
endforeach()

set(CMAKE_C_COMPILER "${RNQNX_LLVM_BIN}/clang")
set(CMAKE_CXX_COMPILER "${RNQNX_LLVM_BIN}/clang++")
set(CMAKE_AR "${RNQNX_LLVM_BIN}/llvm-ar" CACHE FILEPATH "")
set(CMAKE_RANLIB "${RNQNX_LLVM_BIN}/llvm-ranlib" CACHE FILEPATH "")

# clang has no QNX operating-system triple, so the target is bare AArch64 ELF and
# the macros that the SDP's gcc driver predefines are supplied by hand (taken
# from `qcc -Vgcc_ntoaarch64le -dM -E`). -DQNX_LIBM_BUILTINS makes libc++'s math
# wrappers use compiler builtins, which clang needs for isinf/isnan.
set(_libcxx "${RNQNX_QNX_TARGET}/usr/include/c++/v1")
set(_common "--target=aarch64-unknown-none-elf -fPIC -fuse-cxa-atexit -fgnuc-version=12.2.0")
string(APPEND _common " --sysroot=${RNQNX_QNX_TARGET}")
# qcc adds -fstack-protector-strong by itself; clang called directly does not.
string(APPEND _common " -fstack-protector-strong")
# FORTIFY stays off in this lane, and -U_FORTIFY_SOURCE keeps it off when a
# target definition such as Qt6::Platform's asks for it (flags come after the
# definitions on the compile line). SDP 8.0.5's fortified headers are written
# for GCC and are unsafe with clang 23, for two reasons:
#
# 1. sys/compiler_gnu.h maps __bvap and __bvap_len to __builtin_va_arg_pack()
#    and __builtin_va_arg_pack_len(), which clang does not implement
#    (https://github.com/llvm/llvm-project/issues/7591). fcntl_chk.h,
#    stdio_chk.h, wchar_chk.h, syslog_chk.h, mqueue_chk.h, semaphore_chk.h,
#    sys/ioctl_chk.h and sys/neutrino_chk.h fail to compile.
# 2. Undefining __bvap when clang lacks the builtin, so those headers compile,
#    gives wrong code. In C the wrappers are __gnu_inline__, and clang drops
#    every one that calls its function through an asm label (read, fgets,
#    readlink and the rest) without a diagnostic. In C++ __ALWAYS_INLINE has no
#    __gnu_inline__ (it is added only under __GNUC_STDC_INLINE__), so each
#    wrapper is an inline definition of read or strcpy whose body calls the same
#    symbol, and clang 23 at -O2 turns
#      int f(char *d, const char *s, int fd)
#      { char b[16]; strcpy(d, s); return (int)read(fd, b, sizeof b); }
#    into an unconditional call to __fortify_fail_overflow_dst.
#
# The SDP ships no clang variant of these headers (no __has_builtin,
# pass_object_size or diagnose_if path). Dawn built with qcc
# (scripts/webgpu/build-dawn.sh and qnx-8.0.cmake) gets FORTIFY. Objects built
# here are linked by qcc, which supplies -pie, -z relro and -z now.
string(APPEND _common " -U_FORTIFY_SOURCE")
foreach(_flags_var CMAKE_C_FLAGS CMAKE_CXX_FLAGS
    CMAKE_C_FLAGS_RELEASE CMAKE_CXX_FLAGS_RELEASE
    CMAKE_C_FLAGS_MINSIZEREL CMAKE_CXX_FLAGS_MINSIZEREL
    CMAKE_C_FLAGS_RELWITHDEBINFO CMAKE_CXX_FLAGS_RELWITHDEBINFO)
  if("${${_flags_var}}" MATCHES "-D[ ]*_FORTIFY_SOURCE")
    message(FATAL_ERROR
      "${_flags_var} defines _FORTIFY_SOURCE. The QNX clang toolchain cannot use "
      "SDP 8.0.5's fortified headers; see cmake/toolchains/qnx-8.0-clang.cmake.")
  endif()
endforeach()
string(APPEND _common " -D__QNX__=800 -D__QNXNTO__ -D__LITTLEENDIAN__ -D__unix__ -D__unix")
string(APPEND _common " -D_QNX_SOURCE -DQNX_LIBM_BUILTINS")
# The SDP's libc++.so was built by gcc and does not export every member that
# the headers' extern templates promise (for example basic_ostringstream::str()
# const&), so clang objects would fail to link. Without the extern templates
# clang instantiates those members itself.
string(APPEND _common " -D_LIBCPP_DISABLE_EXTERN_TEMPLATE")
# The bare-metal triple does not add the sysroot's include directory by itself.
set(_sysinc "-isystem ${RNQNX_QNX_TARGET}/usr/include")
set(CMAKE_C_FLAGS_INIT "${_common} ${_sysinc}")
# The SDP ships libc++; it has to come before the C headers, and clang must not
# look for a host C++ library.
set(CMAKE_CXX_FLAGS_INIT "${_common} -nostdinc++ -isystem ${_libcxx} ${_sysinc}")

# Nothing can be linked on the build host, so configure checks stop at objects.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_FIND_ROOT_PATH "${RNQNX_QNX_TARGET}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
