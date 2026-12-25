# Tools

> **Legend.** `*` after a field name marks a property that is required by the JSON schema. For input parameters this means the caller must pass the value. For output fields it means the value is always present within its enclosing object. Nested `*` is scoped to the parent object's presence — required nested fields are only guaranteed when the optional parent object is emitted.

## C/C++ Compiler Info  Diagnostics

- [get_diagnostic_info](tools/get_diagnostic_info.md) — Collects and returns a structured snapshot of CLion’s C/C++ diagnostics for the current project. Use this to attach a reproducible state 

## C/C++ Toolchains

- [check_toolchain](tools/check_toolchain.md) — Checks whether a C/C++ toolchain actually works, by running a throwaway CMake configure with it.
- [create_toolchain](tools/create_toolchain.md) — Adds a C/C++ toolchain. Toolchains are shared by every project opened in this IDE.
- [delete_toolchain](tools/delete_toolchain.md) — Removes a C/C++ toolchain, from every project opened in this IDE at once.
- [update_toolchain](tools/update_toolchain.md) — Updates fields of an existing C/C++ toolchain, for every project opened in this IDE at once.

## CMake Project Configuration

- [create_cmake_profile](tools/create_cmake_profile.md) — Adds a new CMake profile to the currently-loaded CMake project.
- [disable_cmake_profiles](tools/disable_cmake_profiles.md) — Disables the named CMake profiles of the currently-loaded CMake project.
- [enable_cmake_profiles](tools/enable_cmake_profiles.md) — Enables the named CMake profiles of the currently-loaded CMake project.
- [load_cmake](tools/load_cmake.md) — Reloads the CMake project, running CMake for every enabled profile.
- [update_cmake_profile](tools/update_cmake_profile.md) — Changes fields of an existing CMake profile of the currently-loaded CMake project.

