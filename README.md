# core Flight System (cFS) Asp Scripting Platform Application

## Introduction

Asp is a set of tools for running Python-like scripts in a variety of
platforms. Asp is designed specifically for embedded and real-time systems.
This application hosts Asp within the cFS platform.

## Software required

- cFS Framework (cFE, OSAL, PSP)

    - An integrated bundle can be obtained [here](https://github.com/nasa/cfs).

- Asp, available [here](https://github.com/asplang/asp).

    - Build and install Asp for the target environment according to the
      instructions and ensure that the Asp generator, compiler and engine
      library are available via the applicable paths, and that environment
      variables `ASP_SPEC_INCLUDE` and `ASP_INCLUDE` are set up appropriately.

    - Once built, you may want to point the environment variable
      `ASP_SPEC_FILE` to the generated asp\_script\_api.aspec file for the
      benefit of script writers.
        - See below for notes on building for cross-compilation environments.

    - For more information on Asp, see this [site](https://asplang.org).

## Build configuration

The following constants may be defined in the global configuration CMake file
before building the software. Some of them use a default value if not set.
Others must be set explicitly.

- `ASP_MAX_ENGINES`:
    - Defaults to 1 if unspecified. Maximum value is 32.
    - Engine configuration tables should have one entry for each engine.

- `ASP_MAX_ENGINE_MEMORY`:
    - This is the amount of memory reserved for all engines, in bytes.

- `ASP_MAX_PATH_LEN`:
    - The maximum length of the script path name specified in the
      `START_SCRIPT` command. Defaults to 128 bytes.

- `ASP_MAX_ARGS_LEN`:
    - The maximum length of the arguments string that is passed to a script
      via the `START_SCRIPT` command. Defaults to 128 bytes.

- `ASP_MAX_PROGRESS_MSG_LEN`:
    - The maximum length of the text string in the progress telemetry message.
      Defaults to 128 bytes.

- `ASP_MAX_CMD_PAYLOAD_LEN`:
    - The maximum number of bytes in the payload of a command message sent via
      the script-callable `send_command` function. Defaults to 1024.

- `ASP_MAX_TLM_PAYLOAD_LEN`:
    - The maximum number of bytes in the payload of a telemetry message sent
      via the script-callable `send_telemetry` function. Defaults to 2048.

The application's message IDs are defined in config/default\_asp\_msgids.h and
may be overridden in the global configuration CMake file if desired.

## Configuration tables

Configuration tables define the following items.

- Default number of steps to execute before requiring a "kick". Specify zero
  to allow scripts to run without requiring a kick, but be aware that a script
  could "run away" if it fails to wait for a message, sleep, or end on its own.
    - Each engine's limit is individually set to the default when the table is
      loaded.
    - Afterwards, an engine's step limit may be changed (or disabled) via the
      `STEP_LIMIT` command. See commands, below.

- Engine configurations, one entry per engine. Each entry specifies:
    - Number of data entries for the engine's data area. Each entry takes 16
      bytes.
    - Number of code pages.
    - Size of each code page, in bytes.
    - Whether the engine is enabled or disabled at startup.

The size of each engine's code area is determined by multiplying the number of
code pages by the size of each code page. Ensure the total number of bytes
inferred by the engine configurations does not exceed `ASP_MAX_ENGINE_MEMORY`.
Any engine may be unconfigured by specifying zero for the number of code pages,
the number of bytes per code page, or the number of data entries. A new table
may be loaded when all of the current engines are idle (i.e., not running a
script).

## Commands

In addition to the usual `NOOP` and `RESET_COUNTERS` commands, the following
commands are defined:

- `RESET_ALL_ENGINES`:
    - Execution of any scripts is ceased and all engines are reset, resetting
      the configuration according to the currently loaded configuration table.

- `KICK`:
    - For all engines identified in the command's engine mask, reset the
      remaining number of steps to execute to the limit. If the engine is not
      limited, this command has no effect on the engine.

- `STEP_LIMIT`:
    - Set the step limit for all engines identified in the commands' engine
      mask. A value of zero disables limiting for the identified engines.
      An option exists that allows the system-wide default step limit (the one
      defined in the configuration table) to be applied.

- `START_SCRIPT`:
    - Start a script in an engine. The script may be started immediately or at
      a later time. Script arguments may be specified.

- `STOP_SCRIPTS`:
    - Cause execution of any scripts running in the engines identified by the
      command's engine mask to cease. Continuing execution is not possible.

- `ENABLE_ENGINES`:
    - All engines identified by the command's engine mask are enabled, meaning
      that a script may be started in them.

- `DISABLE_ENGINES`:
    - All engines identified by the command's engine mask are disabled, meaning
      that any scripts running in any of the engines are allowed to finish, but
      once an engine's execution ends (either successfully or in error), a new
      script cannot be started until the engine is re-enabled.

## Cross-building Asp for target environments

The Asp software may be built in a number of ways to accommodate different
target platforms. The build system uses CMake. By default, the build system
builds everything, including compiler, spec generator, and the engine library.
In a cross build scenario, the tools and the engine library can be built
separately.

To build only the tools for running on the host system, use the `cmake` option
`-DBUILD_FOR_HOST=ON`. This will build the compiler (aspc), generator (aspg),
and the aspinfo utility. The tools may be installed to the local system as
usual with `sudo make install`.

To build for use with the target application, use `-DBUILD_FOR_TARGET=ON`,
`-DINSTALL_DEV=ON` and `-DCMAKE_TOOLCHAIN_FILE=...`, specifying the toolchain
file for the target system. To install the headers and the target version of
the engine libraries to a specific directory, the `DESTDIR` variable can be
used with `make`, as in `DESTDIR=installPath make install`. The destination
directory can then be used as the root for include and library paths in the cFS
build.
