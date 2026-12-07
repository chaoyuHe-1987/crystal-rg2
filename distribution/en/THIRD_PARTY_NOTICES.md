# Third-party notices

The original RG2 notice is in [LICENSE](LICENSE). Each notice below applies to the named component.

| Component | Use | Notice |
|---|---|---|
| spglib | C sources distributed with RG2 v2.0.1, including their original file headers | [spglib](licenses/spglib.txt) |
| Zig compiler runtime support | Standalone Linux and Windows release binaries | [Zig](licenses/zig.txt) |
| musl | C runtime in the static Linux executable | [musl](licenses/musl.txt) |
| mingw-w64 | Windows cross-build support code | [mingw-w64](licenses/mingw-w64.txt) |
| LLVM libc++, libc++abi and libunwind | C++ and exception-handling runtime support in Zig/Clang builds | [libc++](licenses/libcxx.txt), [libc++abi](licenses/libcxxabi.txt), [libunwind](licenses/libunwind.txt) |

Bond Studio installs ASE, NumPy and the spglib Python package through pip on first use. Those packages ship their own notices and are installed separately. Version constraints are in `tools/bond-studio/requirements.txt`.

The repository also tests native builds with GCC and MSYS2 UCRT64. When redistributing a new build, retain the notices for the runtime libraries used for that build.
