# core Flight System (cFS) Asp Scripting Platform Application

## Introduction

Asp is a set of tools for running Python-like scripts in a variety of
platforms. Asp is designed specifically for embedded and real-time systems.
This application hosts Asp within the cFS platform.

## Software Required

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
