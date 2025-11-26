cmake_minimum_required(VERSION 3.12)
project(
  example 
  VERSION 0.1.0
  LANGUAGES C CXX OBJCXX
)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_COLOR_DIAGNOSTICS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_compile_definitions(DEBUG)
elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
  add_compile_definitions(RELEASE)
endif()

# Platform detection and renderer selection
if(APPLE)
  option(ENABLE_METAL "Enable Metal renderer" ON)
  set(DEFAULT_RENDERER "Metal")
elseif(WIN32)
  option(ENABLE_D3D12 "Enable Direct3D 12 renderer" ON)
  option(ENABLE_VULKAN "Enable Vulkan renderer" OFF)
  set(DEFAULT_RENDERER "D3D12")
elseif(UNIX)
  option(ENABLE_VULKAN "Enable Vulkan renderer" ON)
  set(DEFAULT_RENDERER "Vulkan")
endif()

# Add renderer compile definitions
if(ENABLE_METAL)
  add_compile_definitions(ENABLE_METAL)
endif()
if(ENABLE_D3D12)
  add_compile_definitions(ENABLE_D3D12)
endif()
if(ENABLE_VULKAN)
  add_compile_definitions(ENABLE_VULKAN)
endif()

# GLFW configuration
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

add_subdirectory(external/glfw)

# Collect source files separately by type
file(GLOB_RECURSE C_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c")
file(GLOB_RECURSE CPP_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

file(GLOB_RECURSE HEADERS 
  "${CMAKE_CURRENT_SOURCE_DIR}/include/*.h" 
  "${CMAKE_CURRENT_SOURCE_DIR}/include/*.hpp"
)

# Combine all sources
set(SOURCES ${C_SOURCES} ${CPP_SOURCES})

add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})

target_include_directories(${PROJECT_NAME} PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${GLFW_INCLUDE_DIR}
)

# Base libraries
target_link_libraries(${PROJECT_NAME} PRIVATE
  glfw
)

# Platform-specific configuration
if(APPLE AND ENABLE_METAL)
  # Add metal-cpp include path
  target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/external/metal-cpp
  )
  
  # Find Metal frameworks
  find_library(METAL_LIBRARY Metal REQUIRED)
  find_library(FOUNDATION_LIBRARY Foundation REQUIRED)
  find_library(QUARTZCORE_LIBRARY QuartzCore REQUIRED)
  find_library(COCOA_LIBRARY Cocoa REQUIRED)
  
  target_link_libraries(${PROJECT_NAME} PRIVATE
    ${METAL_LIBRARY}
    ${FOUNDATION_LIBRARY}
    ${QUARTZCORE_LIBRARY}
    ${COCOA_LIBRARY}
  )
  
  # Add Metal shader compilation
  set(METAL_SHADER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders/metal")
  set(METAL_SHADER_OUTPUT_DIR "${CMAKE_BINARY_DIR}/shaders/metal")
  
  # Find all .metal shader files
  file(GLOB METAL_SHADERS "${METAL_SHADER_DIR}/*.metal")
  
  if(NOT METAL_SHADERS)
    message(WARNING "No Metal shaders found in ${METAL_SHADER_DIR}")
  else()
    list(LENGTH METAL_SHADERS SHADER_COUNT)
    message(STATUS "Found ${SHADER_COUNT} Metal shaders")
  endif()
  
  # Create output directory for compiled shaders
  file(MAKE_DIRECTORY ${METAL_SHADER_OUTPUT_DIR})
  
  set(METAL_AIR_FILES "")
  
  # Compile each Metal shader to .air
  foreach(SHADER ${METAL_SHADERS})
    get_filename_component(SHADER_NAME ${SHADER} NAME_WE)
    set(SHADER_OUTPUT "${METAL_SHADER_OUTPUT_DIR}/${SHADER_NAME}.air")
    
    # Compile .metal to .air
    add_custom_command(
      OUTPUT ${SHADER_OUTPUT}
      COMMAND xcrun -sdk macosx metal -c ${SHADER} -o ${SHADER_OUTPUT} -I ${METAL_SHADER_DIR}
      DEPENDS ${SHADER}
      COMMENT "Compiling Metal shader: ${SHADER_NAME}.metal"
      VERBATIM
    )
    
    list(APPEND METAL_AIR_FILES ${SHADER_OUTPUT})
  endforeach()
  
  # Link ALL .air files into ONE combined .metallib
  set(COMBINED_METALLIB "${METAL_SHADER_OUTPUT_DIR}/shaders.metallib")
  add_custom_command(
    OUTPUT ${COMBINED_METALLIB}
    COMMAND xcrun -sdk macosx metallib ${METAL_AIR_FILES} -o ${COMBINED_METALLIB}
    DEPENDS ${METAL_AIR_FILES}
    COMMENT "Linking combined Metal library: shaders.metallib"
    VERBATIM
  )
  
  # Add custom target for shader compilation
  add_custom_target(metal_shaders ALL DEPENDS ${COMBINED_METALLIB})
  add_dependencies(${PROJECT_NAME} metal_shaders)
  
  # Copy combined shader library to output directory
  add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
    ${COMBINED_METALLIB}
    $<TARGET_FILE_DIR:${PROJECT_NAME}>/shaders/metal/shaders.metallib
    COMMENT "Copying combined Metal shader library to output directory"
  )
  
elseif(WIN32 AND ENABLE_D3D12)
  # Direct3D 12 libraries
  target_link_libraries(${PROJECT_NAME} PRIVATE
    d3d12
    dxgi
    d3dcompiler
  )
  
elseif(ENABLE_VULKAN)
  # Find Vulkan
  find_package(Vulkan REQUIRED)
  target_link_libraries(${PROJECT_NAME} PRIVATE
    Vulkan::Vulkan
  )
endif()

# Set output directories
set_target_properties(${PROJECT_NAME} PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
  RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
)

# Print configuration summary
message(STATUS "=== Build Configuration ===")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "Platform: ${CMAKE_SYSTEM_NAME}")
if(APPLE AND ENABLE_METAL)
  message(STATUS "Renderer: Metal (using metal-cpp)")
  message(STATUS "Metal shaders: ${METAL_SHADER_DIR}")
elseif(WIN32 AND ENABLE_D3D12)
  message(STATUS "Renderer: Direct3D 12")
elseif(ENABLE_VULKAN)
  message(STATUS "Renderer: Vulkan")
endif()
message(STATUS "===========================")
