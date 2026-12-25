---
name: cmake-project-configuration
description: "CMake project configuration in JetBrains IDEs. Use when the user wants to set up or fix a failing CMake configuration."
allowed-tools: execute_tool
---

# CMake Project Configuration

## Purpose

Set up or fix the project's CMake configuration in IDE to reach the user's target configuration.

## Activation Gate (tool availability)

Use this skill only when:
- `execute_tool` tool is available.
- The CMake configuration router tools listed in [reference/tools.md](reference/tools.md) are available (each invoked via `execute_tool`).

If they are unavailable: state the unavailability and continue without using this skill.

## Configuration Workflow

Follow these steps in order:

1. Follow the [Gather context](#gather-context) instructions.
2. Determine the CMake entrypoint: the target project root.
3. Determine the environment the target configuration requires. Two types:
   - (a) A script that initializes the environment for the project (e.g. venv `activate`, SDK, custom). It goes in the `environment` field of the toolchain the profile selects. See [reference/toolchains.md](reference/toolchains.md).
   - (b) The remaining environment variables the CMake command should read go in the CMake profile environment field.
4. Determine the custom CMake arguments: the cache variables (`-D…`), the generator (`-G`), the build directory (`-B`) and build type.
5. Follow the [Profile Configuration](#profile-configuration) instructions.
6. Call the `load_cmake` tool. Pass the `projectRoot` parameter if the target project root differs from the currently loaded one. Read the configuration output.
7. If the configuration fails, read the error, troubleshoot, and iterate over previous steps. If you get blocked stop and report to the user.
8. Verify: call `get_diagnostic_info` with `includeLanguageWorkspace` true and confirm the resolve configurations match the user target configuration.

## Gather context

1. Explore the project. Read its documentation, CMakeLists.txt, CMake presets and other configuration files. 
2. Determine whether the project uses a specific configuration framework or SDK.
3. Call `get_diagnostic_info` tool with `includeToolchains` and `includeBuildSystemWorkspaces` flags set true and read the existing toolchains and CMake profiles.
4. Ask the user about the setup they use outside the IDE to configure or build successfully. Treat this as the source of truth for how the project should be configured.

If the user cannot provide a target configuration, ask questions until one is defined.

The *target configuration* means *what* is being configured, not *how*. It should be unambiguous.

## Profile Configuration

First determine whether the profile for the target configuration is preset-derived, then follow A or B.

### A — Preset-derived profile: the preset file is the source of truth.

Never modify `CMakePresets.json` directly: it is shared across the team and version-controlled. Put your changes in `CMakeUserPresets.json`, inheriting the project preset and overriding only the fields that differ. Use a name that is unique across both files.

After creating or modifying presets, call `load_cmake` so the IDE can generate the corresponding CMake profiles.

#### Example

```json
{
  "version": 3,
  "cmakeMinimumRequired": { "major": 3, "minor": 21 },
  "configurePresets": [
    {
      "name": "<base-preset>-clion",
      "displayName": "<human readable name>",
      "description": "<what this override changes and why>",
      "inherits": "<base-preset>",
      "binaryDir": "<build-dir>",
      "cacheVariables": { "<VAR>": "<value>" },
      "environment": { "<VAR>": "<value>" },
      "vendor": { "jetbrains.com/<ide>": { "toolchain": "<selected toolchain>" } }
    }
  ]
}
```

Some IDE-only settings have no CMake preset field and are expressed in the vendor section instead:

```json
"vendor": { "jetbrains.com/<ide>": { "<setting>": "<value>" } }
```

### B — Profile is not preset-derived.
Create a CMake profile with `create_cmake_profile` in accordance with gathered env vars and arguments. If needed, use `update_cmake_profile` to adjust existing profiles.

Use `enable_cmake_profiles` and `disable_cmake_profiles` to control which profiles are active.

#### Tool Call Example

CMake invocation example:

```bash
SDK_ROOT=<sdk-root> cmake -S . -B cmake-build-debug -G Ninja -DBOARD=<board> -DCMAKE_TOOLCHAIN_FILE=<toolchain-file>
```

```powershell
$env:SDK_ROOT = "<sdk-root>"
cmake -S . -B cmake-build-debug -G Ninja -DBOARD=<board> -DCMAKE_TOOLCHAIN_FILE=<toolchain-file>
```

Reproduced as a profile creation command:

```
execute_tool(command="create_cmake_profile --name debug
  --buildType Debug --generationDir cmake-build-debug
  --generationOptions '-G Ninja -DBOARD=<board> -DCMAKE_TOOLCHAIN_FILE=<toolchain-file>'
  --environment '{"SDK_ROOT":"<sdk-root>"}' --disableOthers true")
```

## Toolchains Tools
If you need to create, update or delete IDE toolchains, read [reference/toolchains.md](reference/toolchains.md)

Selection of an existing toolchain can be done during profile configuration.

## Tool Instructions

All tools are invoked through the universal router:
`execute_tool(command="<tool> --arg value ...")`. Do not call the underlying handles directly.

Router argument rules:
- Every `--param` must be followed by a value; bare flags are not supported.
- Boolean params need an explicit `true`/`false`.
- Omit optional params entirely instead of passing `""`, `"/"`, `"."`, `"__omit__"`, or other sentinels.
- Values with spaces must be quoted: `--filePath '/home/me/My Project/CMakeLists.txt'`.
- Do not use `--paramName=value`: the parser treats the whole `--name=val` token as a parameter name and fails with `Parameter '...' requires a value`.
- Pass projectPath as a top-level parameter of execute_tool itself. Never do it inside the command string.
- Array/object params take a JSON value in single quotes

Always load the tool index at [reference/tools.md](reference/tools.md) before calling any tool. Open only the linked per-tool file of the tool you want to run.

## Guardrails

- Never use the CLI to reload CMake. When a CMake project load is needed, use the `load_cmake` tool.
- Never pass `--help` in tool commands.
