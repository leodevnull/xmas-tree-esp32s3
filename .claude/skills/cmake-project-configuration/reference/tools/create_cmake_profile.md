# create_cmake_profile
Fails if a profile with the same `name` already exists.<br/>The profile is persisted but not applied until the next `load_cmake`.

## Parameters
| Name | Type | Description |
| --- | --- | --- |
| name* | string | The name of the profile |
| buildType | string | The `CMAKE_BUILD_TYPE`, e.g. `Debug` or `Release`. Defaults to `Debug` |
| toolchainName | string | Name of an existing toolchain. Omit for the default |
| generationOptions | string | CMake configure options as a single string, e.g. `-D<VAR>=<VALUE>` or `-G <generator>` |
| environment | object | Environment variables for the CMake process |
| passSystemEnvironment | boolean | When `true` (default), inherit the system environment and add `environment` on top; when `false`, use only `environment` |
| generationDir | string | The CMake build directory (`-B`). Absolute or relative to the project base directory |
| buildOptions | string | Build-tool options for the build step |
| enabled | boolean | Whether the profile is enabled. Defaults to `true` |
| disableOthers | boolean | Disable every other profile. Defaults to `false` |
| timeoutMs | integer | Timeout in milliseconds |
| projectPath | string | The project path. Pass this value ALWAYS if you are aware of it. It reduces numbers of ambiguous calls. <br/>In the case you know only the current working directory you can use it as the project path.<br/>If you're not aware about the project path you can ask user about it. |

## Output
| Name | Type | Description |
| --- | --- | --- |
| profiles* | array[object] | The full profile list after the mutation, including disabled profiles, in IDE order. |
| &nbsp;&nbsp;[].name* | string | The profile's unique name (used to target it in the update/enable/disable/delete tools). |
| &nbsp;&nbsp;[].displayName* | string | The name shown in the IDE UI; usually equal to `name`. |
| &nbsp;&nbsp;[].buildType* | string | The `CMAKE_BUILD_TYPE`, e.g. `Debug` or `Release`. |
| &nbsp;&nbsp;[].toolchainName | string? | Name of the toolchain the profile uses, or `null` for the default toolchain. |
| &nbsp;&nbsp;[].generationOptions | string? | CMake configure options passed to generation, or `null` if none. |
| &nbsp;&nbsp;[].environment* | object | Extra environment variables for the CMake process (does not include the inherited system environment). |
| &nbsp;&nbsp;[].passSystemEnvironment* | boolean | Whether the system environment is inherited on top of `environment`. |
| &nbsp;&nbsp;[].generationDir | string? | The CMake build directory (`-B`), or `null` when the IDE default is used. |
| &nbsp;&nbsp;[].buildOptions | string? | Build-tool options for the build step, or `null` if none. |
| &nbsp;&nbsp;[].enabled* | boolean | Whether the profile is enabled; only enabled profiles run CMake on the next `load_cmake`. |
| &nbsp;&nbsp;[].fromPreset* | boolean | Whether the profile originates from a CMake preset (`true`) or was created manually (`false`). |

