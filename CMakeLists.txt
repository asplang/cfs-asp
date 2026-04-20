cmake_minimum_required(VERSION 2.6.4)
project(CFS_ASP C)

include_directories(${PROJECT_SOURCE_DIR}/fsw/inc)
include_directories(${PROJECT_BINARY_DIR})

add_custom_command(
    OUTPUT
        "${PROJECT_BINARY_DIR}/asp_script_api.aspec"
        "${PROJECT_BINARY_DIR}/asp_script_api.c"
        "${PROJECT_BINARY_DIR}/asp_script_api.h"
    DEPENDS
        "${PROJECT_SOURCE_DIR}/fsw/src/asp_script_api.asps"
    COMMAND
        ${CMAKE_COMMAND} -E env
        "ASP_SPEC_INCLUDE=$ENV{ASP_SPEC_INCLUDE}:${PROJECT_SOURCE_DIR}/fsw/src"
        aspg "${PROJECT_SOURCE_DIR}/fsw/src/asp_script_api.asps"
    )

# Create the app module.
add_cfe_app(asp
    fsw/src/asp_app.c
    fsw/src/asp_script_print.c
    fsw/src/asp_script_report.c
    fsw/src/asp_script_msg.c
    fsw/src/asp_script_codec.c
    fsw/src/asp_script_time.c
    fsw/src/asp_script_util.c
    "${PROJECT_BINARY_DIR}/asp_script_api.c"
    )

target_include_directories(asp PUBLIC
    config
    )

target_link_libraries(asp
    aspe
    aspm
    )

# Add the config table.
add_cfe_tables(asp_config
    fsw/tables/asp_config.c
    )

# If UT is enabled, then add the tests from the subdirectory
# Note that this is an app, and therefore does not provide
# stub functions, as other entities would not typically make
# direct function calls into this application.
#if (ENABLE_UNIT_TESTS)
#  add_subdirectory(unit-test)
#endif (ENABLE_UNIT_TESTS)
