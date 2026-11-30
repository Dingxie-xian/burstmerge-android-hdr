cmake_minimum_required(VERSION 3.22.1)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(burstmerge_core LANGUAGES CXX)
endif()

option(BURSTMERGE_OPENMP "Use OpenMP for CPU parallelism" ON)
set(upstream ${CMAKE_CURRENT_SOURCE_DIR}/../../../../vendor/burstmerge/libburstmerge)
add_library(burstmerge_core STATIC
    raw_input.cpp
    memory_merge.cpp
    alignment_quality.cpp
    burstmerge_c.cpp
    ${upstream}/src/core/float_image.cpp
    ${upstream}/src/core/pipeline_frame.cpp
    ${upstream}/src/core/profiler.cpp
    ${upstream}/src/core/task_executor.cpp
    ${upstream}/src/align/align.cpp
    ${upstream}/src/align/align_common.cpp
    ${upstream}/src/align/align_pyramid.cpp
    ${upstream}/src/align/align_standard.cpp
    ${upstream}/src/align/align_warp.cpp
    ${upstream}/src/merge/spatial.cpp
)
target_compile_features(burstmerge_core PUBLIC cxx_std_17)
target_compile_definitions(burstmerge_core PRIVATE BURSTMERGE_NO_FREQUENCY BURSTMERGE_NO_DENSE)
set_target_properties(burstmerge_core PROPERTIES
    POSITION_INDEPENDENT_CODE YES
    CXX_EXTENSIONS OFF
    CXX_VISIBILITY_PRESET hidden
)
target_include_directories(burstmerge_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_include_directories(burstmerge_core PRIVATE ${upstream}/include)
if(ANDROID)
    target_compile_options(burstmerge_core PRIVATE -O3)
endif()
if(BURSTMERGE_OPENMP)
    if(ANDROID)
        target_compile_options(burstmerge_core PRIVATE -fopenmp)
        target_link_options(burstmerge_core INTERFACE -fopenmp -static-openmp)
    else()
        find_package(OpenMP REQUIRED COMPONENTS CXX)
        target_link_libraries(burstmerge_core PRIVATE OpenMP::OpenMP_CXX)
    endif()
endif()
