# get_diagnostic_info
when investigating configuration, toolchain, and project model issues. You can control which sections are included via boolean parameters:

## Parameters
| Name | Type | Description |
| --- | --- | --- |
| includeToolchains | boolean | Include Toolchains section<br/>- IDE/system info (product, build, OS, default toolchain)<br/>- All discovered C++ environments (both project-attached and global)<br/>- For each environment: OS type, kind (local/remote/docker/WSL, etc.), toolset path and options, custom compilers, provider-specific extras,<br/>   discovered tools (cmake/make/gdb), path mappings (for remote/Wsl), deployment root path and header-roots cache when available |
| includeBuildSystemWorkspaces | boolean | Include Build System Workspaces section<br/>- One entry per initialized build-system workspace in the project<br/>- Class name, project path, content root<br/>- Workspace-specific sections provided by build-system extension points (e.g., CMake profiles, toolchain names for active environments) |
| includeLanguageWorkspace | boolean | Include Language Engine Workspace section<br/>- Language engine resolve configurations and their source files<br/>- For each source: declared language kind, compiler executable and switches used for analysis<br/>- This is build-system agnostic and reflects what code insight actually uses |
| includeEventSection | boolean | Include Language Engine Workspace Events section<br/>- Raw event log of Language Engine model changes if the registry key cpp.diagnostics.track.events is enabled<br/>- If disabled, returns a placeholder text pointing to the registry key |
| projectPath | string | The project path. Pass this value ALWAYS if you are aware of it. It reduces numbers of ambiguous calls. <br/>In the case you know only the current working directory you can use it as the project path.<br/>If you're not aware about the project path you can ask user about it. |

## Output
| Name | Type | Description |
| --- | --- | --- |
| toolchains | object? |  |
| &nbsp;&nbsp;systemInfo* | object |  |
| &nbsp;&nbsp;&nbsp;&nbsp;ideFullProductName* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;ideBuild* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;osName* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;osVersion* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;osArch* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;defaultToolchainName | string? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;devOptions* | object |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;compressTar* | boolean |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;tarTimeoutMs* | integer |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;resyncSystemCache* | boolean |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;uploadExternalChanges* | boolean |  |
| &nbsp;&nbsp;environments* | array[object] |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].toolchainName* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].osType* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].kind* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].toolSetPath | string? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].options* | array[string] |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].customCCompilerPath | string? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].customCXXCompilerPath | string? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].descriptionExtras* | array[string] |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].tools* | array[object] |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[].name* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[].version | string? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[].executablePath* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].pathMappings | array? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[].localRoot* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[].remoteRoot* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].rootPath | string? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].headerRootsCache | string? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].environmentFile | string? |  |
| buildSystemWorkspaces | object? |  |
| &nbsp;&nbsp;workspaces* | array[object] |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].className* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].state* | NotLoaded \\| Uninitialized \\| Initializing \\| Initialized \\| Loading \\| Loaded |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].projectPath | string? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].contentRoot | string? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].sections | array? |  |
| languageEngineWorkspaceSection | object? |  |
| &nbsp;&nbsp;configurations* | array[object] |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].displayName* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].name* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].variant | string? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;[].sources* | array[object] |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[].path* | string |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[].kind | string? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[].compilerExecutablePath | string? |  |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[].compilerSwitches | string? |  |
| languageEngineWorkspaceEventsSection | object? |  |
| &nbsp;&nbsp;enabled* | boolean |  |
| &nbsp;&nbsp;rawText* | string |  |

