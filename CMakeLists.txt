cmake_minimum_required(VERSION 3.31)
project(RCPSPSolve)

set(CMAKE_CXX_STANDARD 20)

add_executable(RCPSPSolve main.cpp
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
        src/ForwardBackward.h)
