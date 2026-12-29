cmake_minimum_required(VERSION 3.13 FATAL_ERROR) # 3.13+ for GLOB's CONFIGURE_DEPENDS below

project(Simulation)

# Runs here are 10^6+ events with HP hadronic physics - an unoptimised debug
# build (the default when CMAKE_BUILD_TYPE is unset) is not what anyone
# actually wants, so pick Release unless the caller asked for something else.
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type (Release/Debug/RelWithDebInfo/MinSizeRel)" FORCE)
endif()

find_package(Geant4 11.0 REQUIRED ui_all vis_all)

include(${Geant4_USE_FILE})

# CONFIGURE_DEPENDS makes CMake re-glob (and so notice a newly added/removed
# .cc/.hh) on every build, not only when CMakeLists.txt itself changes or the
# build directory is wiped - the plain file(GLOB ...) below it replaced would
# otherwise silently keep building the old file list.
file(GLOB sources CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/*.cc)
file(GLOB headers CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/*.hh)

add_executable(sim ${sources} ${headers})
target_link_libraries(sim ${Geant4_LIBRARIES})

file(GLOB MACRO_FILES
  "*.mac"
)
file(COPY ${MACRO_FILES} DESTINATION ${PROJECT_BINARY_DIR})

file(GLOB DATA_FILES
  "*.dat"
)
file(COPY ${DATA_FILES} DESTINATION ${PROJECT_BINARY_DIR})

add_custom_target(Simulation DEPENDS sim)
