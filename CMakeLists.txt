cmake_minimum_required(VERSION 3.16)
project(TopologyAnalyzer VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(EMSCRIPTEN)
    # Emscripten build for WebAssembly (standalone, no CGAL dependency)
    message(STATUS "Building for WebAssembly with Emscripten")

    add_executable(topology_wasm
        src/cpp/mesh.cpp
        src/cpp/topology_wasm.cpp
    )

    target_include_directories(topology_wasm PRIVATE
        src/cpp
    )

    # Emscripten compile options
    target_compile_options(topology_wasm PRIVATE
        -O3
        -fexceptions
    )

    # Emscripten link options
    set_target_properties(topology_wasm PROPERTIES
        LINK_FLAGS "\
            --bind \
            -s WASM=1 \
            -s MODULARIZE=1 \
            -s EXPORT_NAME='createTopologyModule' \
            -s ALLOW_MEMORY_GROWTH=1 \
            -s MAXIMUM_MEMORY=1GB \
            -s STACK_SIZE=5MB \
            -s EXPORTED_RUNTIME_METHODS=['ccall','cwrap'] \
            -s SINGLE_FILE=0 \
            -s DISABLE_EXCEPTION_CATCHING=0 \
            -O3 \
        "
    )

    # Output to public directory
    set_target_properties(topology_wasm PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/public"
        OUTPUT_NAME "topology"
    )

else()
    # Native build for testing (uses CGAL)
    message(STATUS "Building native executables for testing")

    # Find CGAL for native build
    find_package(CGAL REQUIRED)

    # Source files
    set(TOPOLOGY_SOURCES
        src/cpp/topology_analyzer.cpp
    )

    # Static library
    add_library(topology_lib STATIC ${TOPOLOGY_SOURCES})
    target_include_directories(topology_lib PUBLIC src/cpp)
    target_link_libraries(topology_lib PUBLIC CGAL::CGAL)

    # Mesh generator tool
    add_executable(generate_meshes src/cpp/generate_meshes.cpp)
    target_link_libraries(generate_meshes PRIVATE topology_lib)

    # Test program
    add_executable(test_topology src/cpp/test_topology.cpp)
    target_link_libraries(test_topology PRIVATE topology_lib)

    # Install targets
    install(TARGETS generate_meshes test_topology
        RUNTIME DESTINATION bin
    )
endif()
