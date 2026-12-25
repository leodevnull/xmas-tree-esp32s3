# check_toolchain
Reports which build tool and compilers CMake resolved, and CMake's own error output when it fails.<br/>This starts real processes and can take several seconds.

## Parameters
| Name | Type | Description |
| --- | --- | --- |
| name* | string | The name of the toolchain to check |
| timeoutMs | integer | Timeout in milliseconds (default: 300000).  |
| projectPath | string | The project path. Pass this value ALWAYS if you are aware of it. It reduces numbers of ambiguous calls. <br/>In the case you know only the current working directory you can use it as the project path.<br/>If you're not aware about the project path you can ask user about it. |

## Output
| Name | Type | Description |
| --- | --- | --- |
| name* | string | The name of the toolchain that was checked. |
| buildTool | string? | The build tool (make/ninja) CMake resolved for this toolchain, or `null` if it found none. |
| cCompiler | string? | The C compiler CMake resolved, or `null` if it found none. |
| cxxCompiler | string? | The C++ compiler CMake resolved, or `null` if it found none. |
| error | string? | A short description of why the check failed, or `null` if it succeeded. Tools may still be resolved above even when this is set. |
| errorOutput | string? | CMake's own output for a failed check; head+tail kept when large (see `errorOutputTruncated`). `null` when there is none. |
| errorOutputTruncated* | boolean | Whether `errorOutput` was truncated; if `true`, the middle of the CMake output was dropped. |

