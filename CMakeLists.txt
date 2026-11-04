cmake_minimum_required(VERSION 3.16)
project(csopesy_emulator CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

add_executable(csopesy
    src/main.cpp
    src/Console.cpp
    src/Config.cpp
    src/Instruction.cpp
    src/Process.cpp
    src/Scheduler.cpp
    src/Utils.cpp
)
target_link_libraries(csopesy PRIVATE Threads::Threads)
if(MINGW)
    # Avoid picking up a different MinGW's runtime DLLs from PATH at launch.
    target_link_options(csopesy PRIVATE -static)
endif()

if(MSVC)
    target_compile_options(csopesy PRIVATE /W4)
else()
    target_compile_options(csopesy PRIVATE -Wall -Wextra)
endif()

# Run from the build directory with the sample config next to the executable.
add_custom_command(TARGET csopesy POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/config.txt $<TARGET_FILE_DIR:csopesy>)

add_executable(program_tests
    tests/ProgramTests.cpp
    src/Instruction.cpp
    src/Process.cpp
    src/Utils.cpp
)
target_include_directories(program_tests PRIVATE src)
target_link_libraries(program_tests PRIVATE Threads::Threads)
if(MINGW)
    target_link_options(program_tests PRIVATE -static)
endif()
