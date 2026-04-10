cmake_minimum_required(VERSION 3.16)
project(tree_metrics_extractor_demo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TREE_METRICS_BUILD_GUI "Build the Qt Widgets GUI" ON)

find_package(Eigen3 3.3 REQUIRED)
find_package(PCL 1.12 REQUIRED COMPONENTS common filters surface io)
find_package(PDAL CONFIG QUIET)

include_directories(${PCL_INCLUDE_DIRS})
link_directories(${PCL_LIBRARY_DIRS})
add_definitions(${PCL_DEFINITIONS})

add_library(tree_metrics_extractor
    TreeMetricsExtractor.cpp
)

target_include_directories(tree_metrics_extractor
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(tree_metrics_extractor
    PUBLIC
        Eigen3::Eigen
        ${PCL_LIBRARIES}
)

add_library(tree_metrics_support
    TreeMetricsSupport.cpp
)

target_include_directories(tree_metrics_support
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(tree_metrics_support
    PUBLIC
        tree_metrics_extractor
)

if(PDAL_FOUND)
    target_compile_definitions(tree_metrics_support PRIVATE TREE_METRICS_WITH_PDAL=1)
    target_link_libraries(tree_metrics_support PRIVATE pdalcpp)
endif()

add_executable(tree_metrics_demo
    main.cpp
)

target_link_libraries(tree_metrics_demo
    PRIVATE
        tree_metrics_support
)

if(TREE_METRICS_BUILD_GUI)
    find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)

    add_executable(tree_metrics_gui
        gui_main.cpp
    )

    target_link_libraries(tree_metrics_gui
        PRIVATE
            Qt6::Widgets
            tree_metrics_support
    )
endif()
