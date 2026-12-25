cmake_minimum_required(VERSION 3.16)
project(LinuxSandbox CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

add_executable(sandbox src/main.cpp src/executor.cpp)
target_include_directories(sandbox PRIVATE include)

add_executable(executor_test tests/executor_test.cpp src/executor.cpp)
target_include_directories(executor_test PRIVATE include)

enable_testing()
foreach(name
        Success
        UnknownCommand
        Timeout
        DefaultTimeout
        ClosedOutput
        LargeOutput
        EndlessOutput
        BackgroundProcessIsKilled
        NothingLeftBehind
        InterruptedSystemCalls)
    add_test(NAME ${name} COMMAND executor_test ${name})
endforeach()
