cmake_minimum_required(VERSION 3.20)

# macOS: binario universal (Apple Silicon e Intel), desde macOS 11
if(CMAKE_HOST_APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
endif()
project(ProjectX VERSION 0.1.0 LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJC OBJCXX)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Runtime de C++ estático: el .exe funciona sin instalar nada más
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
configure_file(recursos/version.h.in "${CMAKE_BINARY_DIR}/generated/version.h")

include(FetchContent)
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.92.9b GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(imgui)

set(FUENTES
    src/Main.cpp src/Interfaz.cpp src/Ui.cpp src/Motor.cpp src/Modelo.cpp src/Exportar.cpp src/ColorPaquete.cpp
    # Piezas que vienen de Rotato (ver src/nucleo/LEEME.md)
    src/nucleo/Config.cpp src/nucleo/VideoIO.cpp src/nucleo/Lut.cpp src/nucleo/FalseColor.cpp src/nucleo/Scopes.cpp src/nucleo/FileInput.cpp
    ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp)
set(RECURSOS recursos/color.pak recursos/Inter-Regular.ttf recursos/Inter-SemiBold.ttf "recursos/lut/ARRI LogC4 a Rec 709.cube")

if(WIN32)
    # FFmpeg (LGPL, "shared"): cabeceras para compilar; las DLL van en la carpeta ffmpeg y se cargan al abrir el primer vídeo
    set(FFMPEG_DIR "" CACHE PATH "Carpeta de FFmpeg (con include y bin), p. ej. win64-lgpl-shared")
    if(FFMPEG_DIR AND EXISTS "${FFMPEG_DIR}/include/libavcodec/avcodec.h")
        set(DECODIFICADOR src/nucleo/FileDecoderFFmpeg.cpp)
    else()
        set(DECODIFICADOR src/nucleo/FileDecoderNone.cpp)
        message(STATUS "Sin FFMPEG_DIR: no se podrá leer vídeo")
    endif()
    add_executable(projectx WIN32 ${FUENTES} ${DECODIFICADOR} src/PlatformWin.cpp src/ColorD3D11.cpp src/nucleo/CompositorD3D11.cpp recursos/projectx.rc
        ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
    target_compile_definitions(projectx PRIVATE NOMINMAX UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
    target_link_libraries(projectx PRIVATE d3d11 d3dcompiler dxgi dxguid ole32 oleaut32 uuid comdlg32 shell32 dwmapi)
    if(MSVC)
        target_compile_options(projectx PRIVATE /utf-8 /W3 /O2)
    else()
        target_compile_options(projectx PRIVATE -O2 -Wall)
        target_link_options(projectx PRIVATE -static)
    endif()
    if(FFMPEG_DIR AND EXISTS "${FFMPEG_DIR}/bin")
        file(GLOB FFMPEG_DLLS "${FFMPEG_DIR}/bin/*.dll")
        add_custom_command(TARGET projectx POST_BUILD COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:projectx>/ffmpeg"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FFMPEG_DLLS} "$<TARGET_FILE_DIR:projectx>/ffmpeg")
        target_include_directories(projectx PRIVATE "${FFMPEG_DIR}/include")
    endif()
    foreach(r ${RECURSOS})
        add_custom_command(TARGET projectx POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/${r}" "$<TARGET_FILE_DIR:projectx>")
    endforeach()
    set_target_properties(projectx PROPERTIES OUTPUT_NAME "ProjectX")
elseif(APPLE)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git GIT_TAG 3.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(glfw)
    set(MAC_REC ${RECURSOS} recursos/Inter-LICENSE.txt recursos/projectx.icns)
    set_source_files_properties(${MAC_REC} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set(MM src/PlatformMac.mm src/ColorMetal.mm src/nucleo/CompositorMetal.mm src/nucleo/FileDecoderMac.mm)
    add_executable(projectx MACOSX_BUNDLE ${FUENTES} ${MM} ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_metal.mm ${MAC_REC})
    set_source_files_properties(${MM} ${imgui_SOURCE_DIR}/backends/imgui_impl_metal.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
    set_target_properties(projectx PROPERTIES OUTPUT_NAME "Project X"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/recursos/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_NAME "Project X"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_COPYRIGHT "© Edu Pepillow 2027"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.pepillow.projectx")
    target_link_libraries(projectx PRIVATE glfw "-framework Cocoa" "-framework Metal" "-framework QuartzCore" "-framework IOKit" "-framework CoreVideo"
        "-framework CoreFoundation" "-framework AVFoundation" "-framework CoreMedia" "-framework ImageIO" "-framework CoreGraphics")
    target_compile_options(projectx PRIVATE -O2 -Wall -Wno-unused-parameter)
endif()
target_include_directories(projectx PRIVATE src src/nucleo "${CMAKE_BINARY_DIR}/generated" ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_compile_definitions(projectx PRIVATE IMGUI_DEFINE_MATH_OPERATORS)
