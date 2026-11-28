cmake_minimum_required(VERSION 3.20)
project(PetEvolution LANGUAGES CXX)
if(WIN32)
    enable_language(RC)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(THIRD_PARTY_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party")

set(SDL2_ROOT "${THIRD_PARTY_DIR}/SDL2/x86_64-w64-mingw32")
set(SDL2_IMAGE_ROOT "${THIRD_PARTY_DIR}/SDL2_image/x86_64-w64-mingw32")
set(SDL2_MIXER_ROOT "${THIRD_PARTY_DIR}/SDL2_mixer/x86_64-w64-mingw32")
set(FFMPEG_ROOT "${THIRD_PARTY_DIR}/ffmpeg")

foreach(REQ_DIR IN ITEMS "${SDL2_ROOT}" "${SDL2_IMAGE_ROOT}" "${SDL2_MIXER_ROOT}" "${FFMPEG_ROOT}")
    if(NOT EXISTS "${REQ_DIR}")
        message(FATAL_ERROR "Missing third_party dependency directory: ${REQ_DIR}")
    endif()
endforeach()

add_executable(pet_evolution
    main.cpp
    config/Keymap.cpp
    formats/IniParser.cpp
    formats/RessPack.cpp
    formats/NfbiPack.cpp
    formats/CwjlDict.cpp
    formats/SysDict.cpp
    formats/SaveManager.cpp
    formats/NwfPlayer.cpp
    ui/TextRenderer.cpp
    video/VideoPlayer.cpp
    game/MiniGames.cpp
    game/App.cpp
)

target_compile_definitions(pet_evolution PRIVATE
    SDL_MAIN_HANDLED
    UNICODE
    _UNICODE
)

target_include_directories(pet_evolution PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${SDL2_ROOT}/include"
    "${SDL2_ROOT}/include/SDL2"
    "${SDL2_IMAGE_ROOT}/include"
    "${SDL2_IMAGE_ROOT}/include/SDL2"
    "${SDL2_MIXER_ROOT}/include"
    "${SDL2_MIXER_ROOT}/include/SDL2"
    "${FFMPEG_ROOT}/include"
)

target_link_libraries(pet_evolution PRIVATE
    "${SDL2_ROOT}/lib/libSDL2.dll.a"
    "${SDL2_IMAGE_ROOT}/lib/libSDL2_image.dll.a"
    "${SDL2_MIXER_ROOT}/lib/libSDL2_mixer.dll.a"
    "${FFMPEG_ROOT}/lib/libavformat.dll.a"
    "${FFMPEG_ROOT}/lib/libavcodec.dll.a"
    "${FFMPEG_ROOT}/lib/libavutil.dll.a"
    "${FFMPEG_ROOT}/lib/libswscale.dll.a"
    "${FFMPEG_ROOT}/lib/libswresample.dll.a"
)

if(WIN32)
    target_sources(pet_evolution PRIVATE resources/pet_evolution.rc)
    target_link_libraries(pet_evolution PRIVATE gdi32)
endif()

if(MINGW)
    target_compile_options(pet_evolution PRIVATE -Wall -Wextra -Wno-unused-parameter)
    target_link_options(pet_evolution PRIVATE -static-libstdc++ -static-libgcc)
endif()

# Copy runtime DLLs next to pet_evolution.exe
file(GLOB SDL_RUNTIME_DLLS
    "${SDL2_ROOT}/bin/*.dll"
    "${SDL2_IMAGE_ROOT}/bin/*.dll"
    "${SDL2_MIXER_ROOT}/bin/*.dll"
    "${FFMPEG_ROOT}/bin/avcodec-*.dll"
    "${FFMPEG_ROOT}/bin/avformat-*.dll"
    "${FFMPEG_ROOT}/bin/avutil-*.dll"
    "${FFMPEG_ROOT}/bin/swresample-*.dll"
    "${FFMPEG_ROOT}/bin/swscale-*.dll"
)
foreach(DLL_FILE IN LISTS SDL_RUNTIME_DLLS)
    add_custom_command(TARGET pet_evolution POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${DLL_FILE}" "$<TARGET_FILE_DIR:pet_evolution>"
    )
endforeach()
