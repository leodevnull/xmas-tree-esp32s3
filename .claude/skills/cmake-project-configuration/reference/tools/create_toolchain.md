# create_toolchain
It is appended to the toolchain list.<br/>SSH and Docker toolchains can't be created by this tool.<br/>Use `check_toolchain` to verify the toolchain actually works.<br/>All path parameters are absolute paths on the machine the toolchain runs on; they are not resolved against the project root.

## Parameters
| Name | Type | Description |
| --- | --- | --- |
| name* | string | The name of the toolchain |
| toolSetKind | MINGW \\| CYGWIN \\| MSVC \\| WSL \\| SYSTEM_UNIX_TOOLSET \\| SYSTEM_WINDOWS_TOOLSET \\| SSH \\| DOCKER | The tool-set kind. Omit for the IDE default on this OS |
| toolSetPath | string | The tool-set home directory. Unused by kinds that don't require one, e.g. `SYSTEM_UNIX_TOOLSET`. |
| customCMakePath | string | Custom CMake executable path. Omit for the bundled/detected one. |
| customBuildToolPath | string | Custom build-tool (make/ninja) executable path. Omit for the detected one. |
| customCCompilerPath | string | Custom C compiler executable path. Omit for the tool-set's default. |
| customCXXCompilerPath | string | Custom C++ compiler executable path. Omit for the tool-set's default. |
| environment | string | Path to a shell script the IDE sources to build the process environment for this toolchain. |
| timeoutMs | integer | Timeout in milliseconds (default: 60000).  |
| projectPath | string | The project path. Pass this value ALWAYS if you are aware of it. It reduces numbers of ambiguous calls. <br/>In the case you know only the current working directory you can use it as the project path.<br/>If you're not aware about the project path you can ask user about it. |

## Output
| Name | Type | Description |
| --- | --- | --- |
| toolchains* | array[object] | The full toolchain list after the mutation, in IDE order. |
| &nbsp;&nbsp;[].name* | string | The toolchain's name (used to target it in the update and delete tools). |
| &nbsp;&nbsp;[].toolSetKind* | MINGW \\| CYGWIN \\| MSVC \\| WSL \\| SYSTEM_UNIX_TOOLSET \\| SYSTEM_WINDOWS_TOOLSET \\| SSH \\| DOCKER | The tool-set kind, e.g. `MINGW`, `MSVC`, or `SYSTEM_UNIX_TOOLSET`. |
| &nbsp;&nbsp;[].toolSetPath | string? | The tool-set home directory, or `null` for kinds that don't require one (e.g. `SYSTEM_UNIX_TOOLSET`, `SSH`, `DOCKER`). |
| &nbsp;&nbsp;[].customCMakePath | string? | Custom CMake executable path, or `null` when the bundled/detected one is used. |
| &nbsp;&nbsp;[].customBuildToolPath | string? | Custom build-tool (make/ninja) executable path, or `null` when the detected one is used. |
| &nbsp;&nbsp;[].customCCompilerPath | string? | Custom C compiler executable path, or `null` when the tool-set's default is used. |
| &nbsp;&nbsp;[].customCXXCompilerPath | string? | Custom C++ compiler executable path, or `null` when the tool-set's default is used. |
| &nbsp;&nbsp;[].environment | string? | Path to a shell script the IDE sources to build the process environment for this toolchain, or `null` if none. |
| &nbsp;&nbsp;[].isDefault* | boolean | Whether this is the default toolchain (the first one in the list). |

