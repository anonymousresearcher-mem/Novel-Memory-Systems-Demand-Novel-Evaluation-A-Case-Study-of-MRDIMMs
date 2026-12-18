# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

# Use the desired MinGW environment on PATH, or override both compilers with -D.
# Cross builds should provide target-prefixed compiler paths explicitly.
if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    set(CMAKE_SYSTEM_NAME Windows)
endif()
if(NOT DEFINED CMAKE_C_COMPILER)
    set(CMAKE_C_COMPILER gcc)
endif()
if(NOT DEFINED CMAKE_CXX_COMPILER)
    set(CMAKE_CXX_COMPILER g++)
endif()
