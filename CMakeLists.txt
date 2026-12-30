cmake_minimum_required(VERSION 3.14.0)
project(MakeMMUConfig VERSION 1.0.0 LANGUAGES C)

include(cmake/verstring.cmake)
get_verstring(VERSTRING)

if(NOT TARGET devicetree)
    add_subdirectory(devicetree.resource EXCLUDE_FROM_ALL)
endif()
if(NOT TARGET mailbox)
    add_subdirectory(mailbox.resource EXCLUDE_FROM_ALL)
endif()

# AmigaOS starts a program at its first byte, therefore startup.c has to be the first one
add_executable(MakeMMUConfig
    src/startup.c
    src/main.c
    src/scan.c
    src/regions.c
    src/config.c
    src/update.c
    src/output.c
)

target_include_directories(MakeMMUConfig PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(MakeMMUConfig PRIVATE -Wall -Wextra -Os -fomit-frame-pointer -m68020 -msoft-float -ffreestanding
    -fno-tree-loop-distribute-patterns)
target_compile_definitions(MakeMMUConfig PRIVATE VERSION_STRING="${VERSTRING}")
target_link_options(MakeMMUConfig PRIVATE -ffreestanding -m68020 -nostdlib -nostartfiles -s -Wl,-e,__start)
target_link_libraries(MakeMMUConfig devicetree mailbox)

install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/MakeMMUConfig DESTINATION MakeMMUConfig/)
install(FILES README.md LICENSE DESTINATION MakeMMUConfig/)
