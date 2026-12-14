cmake_minimum_required(VERSION 3.31)
project(RCPSPSolve)


option(BUILD_PYTHON_MODULE "Build Python module" ON)
option(BUILD_EXECUTABLE "Build standalone executable" ON)
set(CMAKE_CXX_STANDARD 20)



set(COMMON_SOURCES
        src/SerialSGS.cpp
        src/SerialSGS.h
        src/RCPSP.cpp
        src/RCPSP.h
        src/priority_rankings.cpp
        src/priority_rankings.h
        src/lbs.cpp
        src/lbs.h
        src/priority_solve.cpp
        src/priority_solve.h
        src/Schedule.cpp
        src/Schedule.h
        src/ForwardBackward.cpp
        src/ForwardBackward.h
        src/regret_sampling.cpp
        src/regret_sampling.h)




if(BUILD_PYTHON_MODULE)
    # Find Python and pybind11
    set(PYBIND11_FINDPYTHON ON)
    include(FetchContent)
    FetchContent_Declare(
            pybind11
            GIT_REPOSITORY https://github.com/pybind/pybind11.git
            GIT_TAG        v2.13.6
    )
    FetchContent_MakeAvailable(pybind11)
    # Python module sources
    set(PYTHON_SOURCES
            ${COMMON_SOURCES}
            bindings.cpp
            src/incomparables.cpp
            src/incomparables.h

    )

    # Create Python modulea
    pybind11_add_module(RCPSPSolve ${PYTHON_SOURCES})

    message(STATUS "Building Python module")
endif()

if(BUILD_EXECUTABLE)
    # Executable sources
    set(EXECUTABLE_SOURCES
            ${COMMON_SOURCES}
            main.cpp
    )

    # Create executable
    add_executable(RCPSPSolve_exe ${EXECUTABLE_SOURCES})

    message(STATUS "Building standalone executable")
endif()