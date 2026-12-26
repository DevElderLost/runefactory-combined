cmake_minimum_required(VERSION 3.20)
project(runefactory C CXX)
set(CMAKE_CXX_STANDARD 20)
set(P "${CMAKE_SOURCE_DIR}/..")
foreach(o TOOLS EXAMPLES DOXYGEN TESTS)
  set(ZYDIS_BUILD_${o} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(${P}/third_party/zydis zydis)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(${P}/third_party/sdl2-src/SDL2-2.32.10 sdl2)

add_subdirectory(${P}/third_party/adrenotools adrenotools)  # driver Vulkan custom (BSD-2)

# Tiap game punya penerjemah dan runtime sendiri, jadi dibuat dua library terpisah.
add_library(rf3 SHARED ${P}/games/rf3/android/os_android.cpp ${P}/games/rf3/android/host_android.cpp ${P}/games/rf3/recomp/recomp.cpp ${P}/games/rf3/recomp/emit_int.cpp ${P}/games/rf3/recomp/emit_vec.cpp ${P}/games/rf3/runtime/rt_guest.cpp ${P}/games/rf3/runtime/rt_seh.cpp ${P}/games/rf3/runtime/rt_crt.cpp ${P}/games/rf3/runtime/rt_core.cpp ${P}/games/rf3/runtime/cheat.cpp ${P}/games/rf3/runtime/rt_steam.cpp ${P}/games/rf3/runtime/second.cpp ${P}/games/rf3/runtime/second_art.cpp ${P}/games/rf3/runtime/win_sync.cpp ${P}/games/rf3/runtime/win_file.cpp ${P}/games/rf3/runtime/win_misc.cpp ${P}/games/rf3/runtime/win_dxvk.cpp ${P}/games/rf3/runtime/win_user.cpp ${P}/games/rf3/runtime/win_audio.cpp ${P}/games/rf3/runtime/d3d.cpp ${P}/games/rf3/runtime/d3d_draw.cpp ${P}/games/rf3/runtime/dxbc.cpp ${P}/games/rf3/runtime/vulkan.cpp ${P}/games/rf3/runtime/vulkan_names.cpp)
target_include_directories(rf3 PRIVATE ${P}/android)  # untuk "../third_party/..."
target_compile_options(rf3 PRIVATE -O2 -g -fno-strict-aliasing -Wno-nontrivial-memcall)
target_link_libraries(rf3 PRIVATE Zydis adrenotools dl log android EGL GLESv3 aaudio)
target_link_options(rf3 PRIVATE -Wl,-z,max-page-size=16384)

add_library(rf4 SHARED ${P}/games/rf4/recomp/recomp.cpp ${P}/games/rf4/recomp/emit_int.cpp ${P}/games/rf4/recomp/emit_vec.cpp ${P}/games/rf4/runtime/rt_core.cpp ${P}/games/rf4/runtime/rt_crt.cpp
  ${P}/games/rf4/runtime/rt_win.cpp ${P}/games/rf4/runtime/rt_gfx.cpp ${P}/games/rf4/runtime/rt_es.cpp ${P}/games/rf4/runtime/rt_pad.cpp ${P}/games/rf4/runtime/rt_comp.cpp ${P}/games/rf4/runtime/rt_video.cpp ${P}/games/rf4/runtime/rt_cheat.cpp ${P}/games/rf4/runtime/host_android.cpp)
target_include_directories(rf4 PRIVATE ${P}/android)
target_compile_options(rf4 PRIVATE -O2 -g -fno-strict-aliasing)
target_link_libraries(rf4 PRIVATE Zydis SDL2 log android mediandk)
target_link_options(rf4 PRIVATE -Wl,-z,max-page-size=16384)
