cmake_minimum_required(VERSION 3.20)
project(ChaosCollection CXX C)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG 6.0
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(raylib)
target_compile_definitions(raylib PRIVATE AUDIO_DEVICE_PERIOD_SIZE_IN_FRAMES=2048 AUDIO_DEVICE_SAMPLE_RATE=48000)   # 43 ms blocks at the rate of TVs and projectors: they stutter with less

find_package(SDL2 QUIET)
if(NOT SDL2_FOUND)
  message(STATUS "SDL2 not found, fetching")
  FetchContent_Declare(SDL2 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-2.30.9 GIT_SHALLOW TRUE)
  set(SDL_SHARED ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(SDL2)
  set(CC_SDL2_TARGET SDL2::SDL2)
else()
  if(TARGET SDL2::SDL2)
    set(CC_SDL2_TARGET SDL2::SDL2)
  else()
    add_library(cc_sdl2 INTERFACE)
    target_include_directories(cc_sdl2 INTERFACE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(cc_sdl2 INTERFACE ${SDL2_LIBRARIES})
    set(CC_SDL2_TARGET cc_sdl2)
  endif()
endif()

file(GLOB_RECURSE CC_SOURCES CONFIGURE_DEPENDS src/*.cpp)
list(FILTER CC_SOURCES EXCLUDE REGEX ".*/main\\.cpp$")
add_library(chaoslib STATIC ${CC_SOURCES})
target_include_directories(chaoslib PUBLIC src)
target_link_libraries(chaoslib PUBLIC raylib ${CC_SDL2_TARGET})
if(APPLE)
  target_link_libraries(chaoslib PUBLIC "-framework OpenGL" "-framework CoreAudio" "-framework AudioToolbox" "-framework CoreFoundation")
endif()
# raylib/SDL headers are third-party: keep their warnings out of our build
get_target_property(RL_INC raylib INTERFACE_INCLUDE_DIRECTORIES)
target_include_directories(chaoslib SYSTEM PUBLIC ${RL_INC} ${SDL2_INCLUDE_DIRS})
target_compile_definitions(chaoslib PRIVATE CC_SOURCE_DIR="${CMAKE_SOURCE_DIR}")   # where phone/start.sh lives for a build run in place
target_compile_options(chaoslib PRIVATE -Wall -Wextra -Wno-unused-parameter)

add_executable(chaos src/main.cpp)
target_link_libraries(chaos PRIVATE chaoslib)
target_compile_options(chaos PRIVATE -Wall -Wextra -Wno-unused-parameter)

enable_testing()
add_executable(chaos_tests tests/unit_tests.cpp)
target_link_libraries(chaos_tests PRIVATE chaoslib)
target_compile_options(chaos_tests PRIVATE -Wall -Wextra -Wno-unused-parameter)
add_test(NAME unit COMMAND chaos_tests)

# ---- headless soak tests (deterministic: same seeds, same result) ----
set(SOAK ${CMAKE_SOURCE_DIR}/tests/winrate.sh $<TARGET_FILE:chaos>)
foreach(SH 1 2 3 4 5 6)
  add_test(NAME bots_shift${SH} COMMAND ${SOAK} ${SH} 7 12 --bots)
  add_test(NAME solo_shift${SH} COMMAND ${SOAK} ${SH} 7 12 --solo)
  # the same crews with a (pretend) phone that rings and decides things: still winnable
  add_test(NAME phone_bots_shift${SH} COMMAND ${SOAK} ${SH} 7 12 --bots --phone-fake)
  add_test(NAME phone_solo_shift${SH} COMMAND ${SOAK} ${SH} 12 24 --solo --phone-fake)
  add_test(NAME handover_shift${SH} COMMAND ${SOAK} ${SH} 5 12 --solo --handover)
  # a crew that does nothing must still be carried to the dump by autopilot when chaos is off
  add_test(NAME autopilot_idle_shift${SH} COMMAND ${SOAK} ${SH} 5 5 --idle --chaos 0)
  # idle crews with full chaos: no invariant may break (outcome is allowed to be a loss)
  add_test(NAME idle_chaos_invariants_shift${SH} COMMAND ${SOAK} ${SH} 0 8 --idle)
  # solo with a human who never touches the pad: the robot buddy must keep the sim healthy
  add_test(NAME solo_idle_invariants_shift${SH} COMMAND ${SOAK} ${SH} 0 8 --solo --idle)
endforeach()
add_test(NAME audio_dump COMMAND chaos --dump-audio ${CMAKE_BINARY_DIR}/wav_test)
