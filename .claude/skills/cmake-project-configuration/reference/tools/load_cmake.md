# load_cmake
Pass `projectRoot` to load a different CMake project root.<br/>Spawns external CMake processes.

## Parameters
| Name | Type | Description |
| --- | --- | --- |
| projectRoot | string | The CMake project root to load.<br/>Absolute or project-relative path to a directory containing a top-level CMakeLists.txt.<br/>Omit to reload the currently loaded root. |
| timeoutMs | integer | Timeout in milliseconds |
| projectPath | string | The project path. Pass this value ALWAYS if you are aware of it. It reduces numbers of ambiguous calls. <br/>In the case you know only the current working directory you can use it as the project path.<br/>If you're not aware about the project path you can ask user about it. |

## Output
| Name | Type | Description |
| --- | --- | --- |
| status* | SUCCEEDED \\| CONFIGURE_FAILED \\| GENERATION_FAILED \\| NOT_CONFIGURED \\| NO_PROFILES_ENABLED \\| CANCELED | Load status:<br/>- `SUCCEEDED`: every profile ran CMake and exited 0<br/>- `CONFIGURE_FAILED`: CMake ran but at least one profile exited non-zero<br/>- `GENERATION_FAILED`: generation started but CMake never launched (e.g. cmake missing or a bad preset)<br/>- `NOT_CONFIGURED`: no top-level CMakeLists.txt at the project root, so generation was skipped<br/>- `NO_PROFILES_ENABLED`: no profile was enabled, so generation was skipped<br/>- `CANCELED`: the reload was canceled — retryable |
| profiles* | array[object] | The CMake output and IDE diagnostics for each profile that ran. |
| &nbsp;&nbsp;[].exitCode* | integer | The CMake process exit code; `0` means the profile configured successfully. |
| &nbsp;&nbsp;[].output* | string | Merged CMake stdout+stderr for this profile; head+tail kept when large (see `outputTruncated`). |
| &nbsp;&nbsp;[].outputTruncated* | boolean | Whether `output` was truncated; if `true`, the middle of the CMake output was dropped. |
| &nbsp;&nbsp;[].diagnostics* | string | Localized IDE hint about the generation, usually empty (only filled for some Cygwin/MinGW cases). |
| projectRoot* | string | The absolute CMake project root in effect. |
| relinked* | boolean | Whether this call pointed the workspace at a different CMake project root. |
| generationErrors | array[string] | CMake launch-failure diagnostics. |

