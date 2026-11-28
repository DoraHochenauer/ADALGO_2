cmake_minimum_required(VERSION 3.20)
project(Scene3D CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(Scene3D src/main.cpp src/Scene.cpp src/KdTree.cpp src/Ui.cpp
        Ray.cpp
        Ray.h)

# OpenGL und GLU sind bei Windows/MinGW schon dabei - keine externen Bibliotheken noetig.
target_link_libraries(Scene3D PRIVATE opengl32 glu32 gdi32 user32)

# Statisch linken, damit die .exe auch ausserhalb von CLion ohne MinGW-DLLs startet.
if(MINGW)
    target_link_options(Scene3D PRIVATE -static-libgcc -static-libstdc++)

    # libwinpthread laesst sich mit dieser MinGW-Version nicht statisch linken -> DLL daneben kopieren.
    get_filename_component(MINGW_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    if(EXISTS "${MINGW_BIN_DIR}/libwinpthread-1.dll")
        add_custom_command(TARGET Scene3D POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${MINGW_BIN_DIR}/libwinpthread-1.dll" "$<TARGET_FILE_DIR:Scene3D>")
    endif()
endif()
