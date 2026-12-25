# Toolchains

Manage C/C++ toolchains.

Toolchains are **application-level**: every project opened in this IDE shares them. Any change you make
affects other projects, so treat them as shared state.

Tools: 

[check_toolchain](tools/check_toolchain.md)

[create_toolchain](tools/create_toolchain.md)

[update_toolchain](tools/update_toolchain.md)

[delete_toolchain](tools/delete_toolchain.md)

[get_diagnostic_info](tools/get_diagnostic_info.md)

## Read

Call `get_diagnostic_info` with `includeToolchains true` to read the list of existing toolchains and their properties.

Make sure you have read this before using the other toolchain tools.

## Update

Never modify a toolchain you did not create — another project may depend on it.

If you need an existing toolchain with project-specific modifications, duplicate it instead:
create a new toolchain named `<original name> (<project name>)` with the modifications applied.

## Check

After every creation or update, run `check_toolchain` on it. Create and update successful calls do not guarantee
the resulting toolchain works.

## Delete

Delete only toolchains you created yourself. Get the user approval before deleting a toolchain.
