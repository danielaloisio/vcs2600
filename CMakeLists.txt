cmake_minimum_required(VERSION 3.16)
project(vcs2600 VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(VCS_BUILD_APP "Build the emulator with SDL2" ON)

add_library(vcs_core STATIC src/cpu.cpp src/cart.cpp src/vcs.cpp)
target_include_directories(vcs_core PUBLIC src)
if(MSVC)
  target_compile_options(vcs_core PRIVATE /W3)
else()
  target_compile_options(vcs_core PRIVATE -Wall -Wextra)
endif()

# Core tests (no SDL needed)
enable_testing()
add_executable(vcs_test tests/test.cpp)
target_link_libraries(vcs_test PRIVATE vcs_core)
add_test(NAME core COMMAND vcs_test)

if(VCS_BUILD_APP)
  find_package(SDL2 CONFIG QUIET)
  if(NOT TARGET SDL2::SDL2 AND NOT TARGET SDL2::SDL2-static)
    if(SDL2_FOUND AND SDL2_LIBRARIES)
      # old packages only define variables
      add_library(SDL2::SDL2 INTERFACE IMPORTED)
      set_target_properties(SDL2::SDL2 PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${SDL2_INCLUDE_DIRS}"
        INTERFACE_LINK_LIBRARIES "${SDL2_LIBRARIES}")
    else()
      message(STATUS "SDL2 not found: downloading the source code")
      include(FetchContent)
      set(SDL_SHARED OFF CACHE BOOL "" FORCE)
      set(SDL_STATIC ON CACHE BOOL "" FORCE)
      set(SDL_TEST OFF CACHE BOOL "" FORCE)
      FetchContent_Declare(SDL2
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-2.30.9
        GIT_SHALLOW ON)
      FetchContent_MakeAvailable(SDL2)
    endif()
  endif()

  add_executable(vcs2600 src/main.cpp)
  if(TARGET SDL2::SDL2main)
    target_link_libraries(vcs2600 PRIVATE SDL2::SDL2main)
  endif()
  if(TARGET SDL2::SDL2)
    target_link_libraries(vcs2600 PRIVATE vcs_core SDL2::SDL2)
  else()
    target_link_libraries(vcs2600 PRIVATE vcs_core SDL2::SDL2-static)
  endif()
  if(MINGW)
    target_link_options(vcs2600 PRIVATE -static-libgcc -static-libstdc++)
  endif()
endif()
