cmake_minimum_required(VERSION 3.16)
project(pjsuaqt LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC OFF)   # 全部用 lambda 连接，无需 Q_OBJECT/moc

find_package(Qt6 REQUIRED COMPONENTS Widgets)

set(PJSUAQT_SOURCES
    src/main.cpp
    src/sipclient.cpp
    src/mainwindow.cpp
)

# ---------------------------------------------------------------------------
# 两条链接 pjproject 的路线（源码本身与平台无关，只有这里分叉）：
#   A. macOS：沿用 autoconf 构建产物（../pjsip/build.mak + */lib/*.a，带 tag 后缀）
#   B. Windows：用 pjproject 自带的 CMake 构建并 install 出的 PjConfig 包，
#      即 find_package(Pj) + 链接 Pj::pjsua2，传递依赖（pjmedia/srtp/codec/系统库）
#      全部由 pjproject 导出的 imported target 自己带，不用手写库列表。
# ---------------------------------------------------------------------------
if(WIN32)
    set(_pj_cmake_default ON)
else()
    set(_pj_cmake_default OFF)
endif()
option(PJSUAQT_USE_PJ_CMAKE "用 pjproject 的 CMake 安装包 (find_package(Pj)) 链接" ${_pj_cmake_default})

if(PJSUAQT_USE_PJ_CMAKE)

    # 默认找 ../pjsip-install（build-windows.bat 的安装前缀）。
    # 可用 -DPJ_DIR=<...>/lib/cmake/Pj 指定（也兼容标准的 -DPj_DIR=）。
    if(NOT Pj_DIR)
        if(PJ_DIR)
            set(Pj_DIR "${PJ_DIR}")
        else()
            set(Pj_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../pjsip-install/lib/cmake/Pj")
        endif()
    endif()
    if(NOT EXISTS "${Pj_DIR}/PjConfig.cmake")
        message(FATAL_ERROR
            "找不到 pjproject 的 CMake 安装包：${Pj_DIR}/PjConfig.cmake\n"
            "请先按 README-Windows.md 构建并安装 pjproject，或用 -DPJ_DIR=<路径> 指定。")
    endif()
    find_package(Pj REQUIRED CONFIG)

    add_executable(pjsuaqt ${PJSUAQT_SOURCES})
    target_include_directories(pjsuaqt PRIVATE src)
    target_link_libraries(pjsuaqt PRIVATE Qt6::Widgets Pj::pjsua2)

else()

    # pjproject 源码根目录（含 build.mak 的那一级）与编译产物的 tag
    set(PJ_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../pjsip" CACHE PATH "pjproject root")
    set(PJ_TAG  "aarch64-apple-darwin27.0.0")

    add_executable(pjsuaqt MACOSX_BUNDLE
        src/main.cpp
        src/sipclient.cpp
        src/mainwindow.cpp
    )

    set_target_properties(pjsuaqt PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_NAME "PJSIP-Qt Client"
        MACOSX_BUNDLE_GUI_IDENTIFIER "edu.bupt.lab.pjsuaqt"
        MACOSX_BUNDLE_BUNDLE_VERSION "1.0"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0"
    )

    target_include_directories(pjsuaqt PRIVATE
        src
        ${PJ_ROOT}/pjlib/include
        ${PJ_ROOT}/pjlib-util/include
        ${PJ_ROOT}/pjnath/include
        ${PJ_ROOT}/pjmedia/include
        ${PJ_ROOT}/pjsip/include
        /opt/homebrew/opt/libvpx/include
    )

    target_compile_definitions(pjsuaqt PRIVATE
        PJ_AUTOCONF=1
        PJ_IS_BIG_ENDIAN=0
        PJ_IS_LITTLE_ENDIAN=1
    )

    target_link_directories(pjsuaqt PRIVATE
        ${PJ_ROOT}/pjsip/lib
        ${PJ_ROOT}/pjmedia/lib
        ${PJ_ROOT}/pjnath/lib
        ${PJ_ROOT}/pjlib-util/lib
        ${PJ_ROOT}/pjlib/lib
        ${PJ_ROOT}/third_party/lib
        /opt/homebrew/lib
        /opt/homebrew/opt/libvpx/lib
        /opt/homebrew/opt/gnutls/lib
    )

    # 与 pjsip/build.mak 中 APP_LDLIBS 一致的静态库顺序（pjsua2 在 pjsua 之前）
    set(PJ_LIBS
        pjsua2-${PJ_TAG}
        pjsua-${PJ_TAG}
        pjsip-ua-${PJ_TAG}
        pjsip-simple-${PJ_TAG}
        pjsip-${PJ_TAG}
        pjmedia-codec-${PJ_TAG}
        pjmedia-videodev-${PJ_TAG}
        pjmedia-audiodev-${PJ_TAG}
        pjmedia-${PJ_TAG}
        pjnath-${PJ_TAG}
        pjlib-util-${PJ_TAG}
        srtp-${PJ_TAG}
        resample-${PJ_TAG}
        gsmcodec-${PJ_TAG}
        speex-${PJ_TAG}
        ilbccodec-${PJ_TAG}
        g7221codec-${PJ_TAG}
        yuv-${PJ_TAG}
        webrtc-${PJ_TAG}
        pj-${PJ_TAG}
        opus ssl crypto m pthread
        SDL2main SDL2
        vpx
        gnutls
    )

    set(APPLE_FRAMEWORKS
        CoreAudio CoreServices AudioUnit AudioToolbox Foundation AppKit
        AVFoundation CoreGraphics QuartzCore CoreVideo CoreMedia
        Metal MetalKit VideoToolbox Cocoa
    )
    foreach(fw ${APPLE_FRAMEWORKS})
        find_library(FW_${fw} ${fw})
        list(APPEND FW_LIBS ${FW_${fw}})
    endforeach()

    target_link_libraries(pjsuaqt PRIVATE Qt6::Widgets ${PJ_LIBS} ${FW_LIBS})

    # 让 .app 能找到 Qt 平台插件（cocoa/offscreen）
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/qt.conf"
         "[Paths]\nPlugins = /opt/homebrew/opt/qtbase/share/qt/plugins\n")
    add_custom_command(TARGET pjsuaqt POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_BINARY_DIR}/qt.conf"
                "$<TARGET_BUNDLE_CONTENT_DIR:pjsuaqt>/MacOS/qt.conf")

endif()
