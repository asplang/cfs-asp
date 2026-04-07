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

    - For more information on Asp, see this [site](https://asplang.org).

## Build configuration

The following constants need to be defined in the global configuration cmake
file before building the software.

- `ASP_MAX_ENGINES`:
    - Defaults to 1 if unspecified. Maximum value is 32.
    - Engine configuration tables should have one entry for each engine.

- `ASP_MAX_ENGINE_MEMORY`:
    - This is the amount of memory reserved for all engines, in bytes.

## Configuration tables

Configuration tables define the following items.

- Number of instructions to execute before requiring a "kick". Specify zero to
  allow scripts to run without requiring a kick, but be aware that a script
  could "run away" if it fails to wait for a message, sleep, or end on its own.

- Engine configurations, one entry per engine. Each entry specifies:
    - Number of data entries for the engine's data area. Each entry takes 16
      bytes.
    - Number of code pages.
    - Size of each code page, in bytes.

The size of each engine's code area is determined by multiplying the number of
code pages by the size of each code page. Ensure the total number of bytes
inferred by the engine configurations does not exceed `ASP_MAX_ENGINE_MEMORY`.
Any engine may be disabled by specifying zero for the number of code pages, the
number of bytes per code page, or the number of data entries. A new table may
be loaded when all of the current engines are idle (i.e., not running a
script).
