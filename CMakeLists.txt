cmake_minimum_required(VERSION 3.16)
project(sioyek VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# This build produces sioyek without Qt: the Qt API surface that the sources call
# is emulated by pdf_viewer/compat.h on top of SDL2/OpenGL/FreeType. See
# pdf_viewer/compat.h and docs/07_PLAN_MAESTRO_DE_PORTEO_Y_ROADMAP.md.
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)
pkg_check_modules(EPOXY REQUIRED epoxy)
pkg_check_modules(FREETYPE REQUIRED freetype2)
pkg_check_modules(FONTCONFIG REQUIRED fontconfig)
pkg_check_modules(CURL REQUIRED libcurl)
pkg_check_modules(SQLITE3 REQUIRED sqlite3)
pkg_check_modules(MUPDF REQUIRED mupdf)

find_package(ZLIB REQUIRED)
find_package(Threads REQUIRED)

# Source set mirrors sioyek/Makefile: 22 C++ sources plus 3 C sources.
# The touchui/ QML widgets and their Qt dependencies are intentionally absent.
add_executable(sioyek
    pdf_viewer/OpenWithApplication.cpp
    pdf_viewer/RunGuard.cpp
    pdf_viewer/book.cpp
    pdf_viewer/checksum.cpp
    pdf_viewer/config.cpp
    pdf_viewer/coordinates.cpp
    pdf_viewer/database.cpp
    pdf_viewer/document.cpp
    pdf_viewer/document_view.cpp
    pdf_viewer/http_client.cpp
    pdf_viewer/input.cpp
    pdf_viewer/main.cpp
    pdf_viewer/main_widget.cpp
    pdf_viewer/mysortfilterproxymodel.cpp
    pdf_viewer/new_file_checker.cpp
    pdf_viewer/path.cpp
    pdf_viewer/pdf_renderer.cpp
    pdf_viewer/pdf_view_opengl_widget.cpp
    pdf_viewer/status_bar.cpp
    pdf_viewer/text_renderer.cpp
    pdf_viewer/ui.cpp
    pdf_viewer/utils.cpp
    pdf_viewer/platform/sdl_window.cpp
    fzf/fzf.c
    pdf_viewer/synctex/synctex_parser.c
    pdf_viewer/synctex/synctex_parser_utils.c
)

target_include_directories(sioyek PRIVATE
    .
    pdf_viewer
    pdf_viewer/synctex
    fzf
    ${SDL2_INCLUDE_DIRS}
    ${EPOXY_INCLUDE_DIRS}
    ${FREETYPE_INCLUDE_DIRS}
    ${FONTCONFIG_INCLUDE_DIRS}
    ${CURL_INCLUDE_DIRS}
    ${SQLITE3_INCLUDE_DIRS}
    ${MUPDF_INCLUDE_DIRS}
)

# SIOYEK_QT6 selects the Qt-compatible API surface provided by compat.h.
# It does not mean "link against Qt"; keep it defined.
target_compile_definitions(sioyek PRIVATE
    SIOYEK_QT6
)

if(WIN32)
  target_compile_definitions(sioyek PRIVATE
        _CRT_SECURE_NO_WARNINGS
        _CRT_NONSTDC_NO_DEPRECATE
        NOMINMAX
  )
endif()

if(UNIX AND NOT APPLE)
  target_compile_definitions(sioyek PRIVATE
        LINUX_STANDARD_PATHS
  )
endif()

# MuPDF is linked dynamically against the system libmupdf. Its own DT_NEEDED
# entries already carry the third-party libraries it was built against, so
# asking for its Libs.private (pkg-config --libs --static) is not necessary and
# only adds spurious direct dependencies to the resulting binary.
target_link_libraries(sioyek PRIVATE
    ${SDL2_LIBRARIES}
    ${EPOXY_LIBRARIES}
    ${FREETYPE_LIBRARIES}
    ${FONTCONFIG_LIBRARIES}
    ${CURL_LIBRARIES}
    ${SQLITE3_LIBRARIES}
    ${MUPDF_LIBRARIES}
    Threads::Threads
    ZLIB::ZLIB
)

target_link_directories(sioyek PRIVATE
    ${SDL2_LIBRARY_DIRS}
    ${EPOXY_LIBRARY_DIRS}
    ${FREETYPE_LIBRARY_DIRS}
    ${FONTCONFIG_LIBRARY_DIRS}
    ${CURL_LIBRARY_DIRS}
    ${SQLITE3_LIBRARY_DIRS}
    ${MUPDF_LIBRARY_DIRS}
)

install(TARGETS sioyek
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

enable_testing()
add_executable(test_compat tests/test_compat.cpp)
target_include_directories(test_compat PRIVATE
    .
    pdf_viewer
    ${SDL2_INCLUDE_DIRS}
)
target_compile_definitions(test_compat PRIVATE SIOYEK_QT6)
target_link_libraries(test_compat PRIVATE
    ${SDL2_LIBRARIES}
    Threads::Threads
)
add_test(NAME compat_unit COMMAND test_compat)
add_test(NAME e2e_xvfb
    COMMAND bash ${CMAKE_SOURCE_DIR}/tests/test_e2e_xvfb.sh $<TARGET_FILE:sioyek> ${CMAKE_SOURCE_DIR}/tutorial.pdf
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)
