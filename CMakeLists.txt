cmake_minimum_required(VERSION 3.15)

project(Downpour
    VERSION 1.0.12
    LANGUAGES CXX
)

# ---------------------------------------------------------------------------
# Universal build by default so the plugin loads in both native Apple Silicon
# and Intel builds of Resolume. Override with -DCMAKE_OSX_ARCHITECTURES=arm64
# for a faster single-arch dev build.
#
# This must sit immediately after project() and before any target is defined.
# CMake latches the architecture list when the first target is created, and
# setting it later is silently ignored -- you get an arm64-only binary that the
# build log calls a success. Verify with `lipo`, never with the log.
# ---------------------------------------------------------------------------
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Apple deprecated the whole OpenGL API in 10.14 and Resolume's plugin interface
# is still OpenGL, so every SDK call warns. Silencing it is not ignoring a
# problem -- there is no alternative API to move to here.
if(APPLE)
    add_compile_definitions(GL_SILENCE_DEPRECATION)
endif()

# MSVC guesses the source encoding from the system code page. This repo is UTF-8
# and the glyph data is full of katakana and block-drawing characters in
# comments, so say so: the failure mode is not a build error, it is a silently
# mangled string literal.
if(MSVC)
    add_compile_options(/utf-8)
endif()

# windows.h defines min and max as macros, which turns every std::min into
# `std::(...)` and fails with an error that names neither min nor windows.h:
#
#   error C2589: '(': illegal token on right side of '::'
#
# Typeface.cpp needs windows.h for the font-directory walk and std::min for the
# glyph fit, so it hits this. Set globally rather than per-file because the next
# file to include windows.h will hit it too, and the error gives no hint what
# happened. Only ever seen on the Windows build -- which is to say only in CI,
# after macOS has already gone green.
if(WIN32)
    add_compile_definitions(NOMINMAX)
endif()

option(DOWNPOUR_BUILD_TOOLS "Build the offline render and measurement harness" ON)

# The FFGL plugin, the FFGL SDK submodule and GLEW are one dependency group,
# and the OpenFX plugin belongs to none of it. Turning this OFF builds the OFX
# plugin alone, with no GL loader anywhere in the configure -- which is what
# the Linux job does, because the FFGL SDK has no Linux path, and GLEW would
# otherwise have to be installed to build something that never calls it.
option(DOWNPOUR_BUILD_FFGL "Build the FFGL plugin (needs the FFGL SDK and, off macOS, GLEW)" ON)

if(DOWNPOUR_BUILD_FFGL)
# ---------------------------------------------------------------------------
# The Resolume FFGL SDK, as a git submodule under external/.
# ---------------------------------------------------------------------------
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/ffgl/CMakeLists.txt")
    message(FATAL_ERROR
        "FFGL SDK not found. Run: git submodule update --init --recursive")
endif()

set(FFGL_BUILD_EXAMPLE_PLUGINS OFF CACHE BOOL "" FORCE)
add_subdirectory(external/ffgl EXCLUDE_FROM_ALL)

endif()  # DOWNPOUR_BUILD_FFGL

# ---------------------------------------------------------------------------
# stb_truetype, vendored as a single public-domain header under external/stb.
# Its one translation unit is source/Typeface.cpp, which defines
# STB_TRUETYPE_IMPLEMENTATION.
# ---------------------------------------------------------------------------
add_library(stb_truetype INTERFACE)
target_include_directories(stb_truetype INTERFACE external/stb)

if(DOWNPOUR_BUILD_FFGL)
# ---------------------------------------------------------------------------
# Everything both plugins share, as an OBJECT library.
#
# OBJECT and not STATIC on purpose, and the same trap applies here as in the
# rest of the fleet: CFFGLPluginInfo registers itself from a file-scope
# constructor and nothing ever references that object by name, so in an archive
# the linker is entitled to drop the whole translation unit -- and the result is
# a bundle that loads, exports plugMain, and reports that it contains no
# plugins.
#
# Note what is NOT in here: SourcePlugin.cpp and EffectPlugin.cpp. Each carries
# its own CFFGLPluginInfo with its own plugin ID, and each is listed directly in
# its own MODULE target below. Putting either in the shared library would
# register both plugins into both bundles.
# ---------------------------------------------------------------------------
add_library(downpour_core OBJECT
    source/Diag.h
    source/Diag.cpp
    source/Glyphs.h
    source/Glyphs.cpp
    source/GlyphData.cpp
    source/Typeface.h
    source/Typeface.cpp
    source/TextSource.h
    source/TextSource.cpp
    source/Corpus.h
    source/Corpus.cpp
    source/Rain.h
    source/Rain.cpp
    source/Controls.h
    source/Controls.cpp
    source/Shaders.h
    source/Shaders.cpp
    source/Downpour.h
    source/Downpour.cpp
    source/ArenaPresets.h
    source/ArenaPresets.cpp
)

target_include_directories(downpour_core PUBLIC source)
target_link_libraries(downpour_core PUBLIC ffgl::sdk stb_truetype)
target_compile_definitions(downpour_core PUBLIC DOWNPOUR_VERSION="${PROJECT_VERSION}")
set_target_properties(downpour_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Arena-native presets: presets/arena/ is compiled in, and the plugin writes it
# into Resolume's Presets folder on first load. See source/ArenaPresets.h. In
# the shared core, so both bundles carry the source's AND the effect's presets:
# whichever loads first installs both, and the other finds them done (one
# ledger, keyed by DP01).
include(cmake/ArenaPresets.cmake)
arena_presets_embed(downpour_core "${CMAKE_CURRENT_SOURCE_DIR}/presets/arena" DP01)

# On Windows/Linux the SDK headers we include pull in <GL/glew.h>. The SDK links
# GLEW privately, so consumers need it too for the include path (and for the
# GLEW_STATIC define the static vcpkg triplet propagates). macOS uses the system
# OpenGL framework and needs none of this.
if(NOT APPLE)
    find_package(GLEW REQUIRED)
    target_link_libraries(downpour_core PUBLIC GLEW::GLEW)
endif()

# ---------------------------------------------------------------------------
# The two plugins. FFGL resolves one plugMain per binary, so a source and an
# effect are two bundles -- not one bundle with two entries.
# ---------------------------------------------------------------------------
function(downpour_add_plugin target entry bundle_name identifier)
    add_library(${target} MODULE ${entry})
    target_link_libraries(${target} PRIVATE downpour_core)

    if(APPLE)
        set_target_properties(${target} PROPERTIES
            BUNDLE TRUE
            BUNDLE_EXTENSION "bundle"
            OUTPUT_NAME "${bundle_name}"
            MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in"
            MACOSX_BUNDLE_BUNDLE_NAME "${bundle_name}"
            MACOSX_BUNDLE_GUI_IDENTIFIER "${identifier}"
            MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        )
        # FFGL hosts resolve plugMain by symbol name, so keep default visibility.
        target_link_libraries(${target} PRIVATE
            "-framework OpenGL"
            "-framework Carbon"
            "-framework AppKit"
        )
    else()
        set_target_properties(${target} PROPERTIES OUTPUT_NAME "${bundle_name}")
    endif()
endfunction()

downpour_add_plugin(DownpourSource source/SourcePlugin.cpp
    "Downpour" "com.stoatworks.ffgl.downpour")
downpour_add_plugin(DownpourEffect source/EffectPlugin.cpp
    "Downpour Over" "com.stoatworks.ffgl.downpour.over")

# ---------------------------------------------------------------------------
# Offline harness. Where the rain is actually verified rather than merely
# previewed: it drives the real plugin class through the real FFGL sequence in a
# headless core-profile context. See tools/dptest.
# ---------------------------------------------------------------------------
if(DOWNPOUR_BUILD_TOOLS AND APPLE)
    add_executable(dptest tools/dptest/main.cpp)
    # zlib ships with the OS, which is why the PNG writer is fifty lines here
    # rather than a vendored dependency.
    target_link_libraries(dptest PRIVATE downpour_core z
        "-framework OpenGL"
        "-framework AppKit"
    )
endif()

# ---------------------------------------------------------------------------
# `cmake --install` drops both bundles straight into the user's Resolume plugin
# folder. Override with -DCMAKE_INSTALL_PREFIX=...
# ---------------------------------------------------------------------------
if(APPLE AND NOT CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    # honour an explicit prefix
elseif(APPLE)
    set(CMAKE_INSTALL_PREFIX "$ENV{HOME}/Documents/Resolume Arena/Extra Effects"
        CACHE PATH "" FORCE)
endif()

endif()  # DOWNPOUR_BUILD_FFGL

# ---------------------------------------------------------------------------
# The OpenFX builds — both plugins in one bundle — for Resolve/Nuke/Natron/
# Vegas. CPU render against the vendored OFX SDK subset under external/openfx
# (C headers + the official C++ Support library, BSD-3). The rain, stream,
# atlas and typeface code is linked straight from source; only the fragment
# shader's per-pixel machinery is mirrored in DownpourOFX.cpp.
# ---------------------------------------------------------------------------
option(BUILD_OFX "Build the OpenFX plugin" ON)

if(BUILD_OFX)
    set(OFX_SDK "${CMAKE_CURRENT_SOURCE_DIR}/external/openfx")

    add_library(DownpourOFX MODULE
        source/ofx/DownpourOFX.cpp
        source/Controls.cpp
        source/Corpus.cpp
        source/Diag.cpp
        source/GlyphData.cpp
        source/Glyphs.cpp
        source/Rain.cpp
        source/TextSource.cpp
        source/Typeface.cpp
        ${OFX_SDK}/Support/Library/ofxsCore.cpp
        ${OFX_SDK}/Support/Library/ofxsImageEffect.cpp
        ${OFX_SDK}/Support/Library/ofxsInteract.cpp
        ${OFX_SDK}/Support/Library/ofxsLog.cpp
        ${OFX_SDK}/Support/Library/ofxsMultiThread.cpp
        ${OFX_SDK}/Support/Library/ofxsParams.cpp
        ${OFX_SDK}/Support/Library/ofxsProperty.cpp
        ${OFX_SDK}/Support/Library/ofxsPropertyValidation.cpp
    )
    target_include_directories(DownpourOFX PRIVATE
        "${OFX_SDK}/include"
        "${OFX_SDK}/Support/include"
    )
    target_link_libraries(DownpourOFX PRIVATE stb_truetype)
    target_compile_definitions(DownpourOFX PRIVATE
        PLUGIN_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
        PLUGIN_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    )

    # Threads, explicitly. The OFX Support library's multi-thread suite calls
    # pthread_create, and on Rocky 8 -- glibc 2.28, the floor Resolve supports
    # -- that still lives in libpthread; libpthread was only folded into libc in
    # glibc 2.34. Leave it out and the plugin compiles, links, passes a symbol
    # check and a glibc-version check, and then fails at dlopen with "undefined
    # symbol: pthread_create". macOS and Windows never show it.
    find_package(Threads REQUIRED)
    target_link_libraries(DownpourOFX PRIVATE Threads::Threads)

    set(OFX_BUNDLE_DIR "${CMAKE_BINARY_DIR}/Downpour.ofx.bundle")
    set_target_properties(DownpourOFX PROPERTIES
        PREFIX ""
        SUFFIX ".ofx"
        OUTPUT_NAME "Downpour"
        LIBRARY_OUTPUT_DIRECTORY "${OFX_BUNDLE_DIR}/Contents/MacOS"
    )
    if(APPLE)
        configure_file(cmake/InfoOFX.plist.in
            "${OFX_BUNDLE_DIR}/Contents/Info.plist" @ONLY)
    elseif(WIN32)
        set_target_properties(DownpourOFX PROPERTIES
            LIBRARY_OUTPUT_DIRECTORY "${OFX_BUNDLE_DIR}/Contents/Win64"
            RUNTIME_OUTPUT_DIRECTORY "${OFX_BUNDLE_DIR}/Contents/Win64"
            LIBRARY_OUTPUT_DIRECTORY_RELEASE "${OFX_BUNDLE_DIR}/Contents/Win64"
            RUNTIME_OUTPUT_DIRECTORY_RELEASE "${OFX_BUNDLE_DIR}/Contents/Win64"
            # MSVC's .exp/.lib for this target; its default directory collides
            # with the FFGL target's, which shares the output base name, and a
            # parallel build then races on the file (LNK1104).
            ARCHIVE_OUTPUT_DIRECTORY "${OFX_BUNDLE_DIR}/importlib"
            ARCHIVE_OUTPUT_DIRECTORY_RELEASE "${OFX_BUNDLE_DIR}/importlib")
    else()
        set_target_properties(DownpourOFX PROPERTIES
            LIBRARY_OUTPUT_DIRECTORY "${OFX_BUNDLE_DIR}/Contents/Linux-x86-64")
    endif()
endif()

if(DOWNPOUR_BUILD_FFGL)
install(TARGETS DownpourSource DownpourEffect
    LIBRARY DESTINATION "."
    BUNDLE  DESTINATION "."
)
endif()  # DOWNPOUR_BUILD_FFGL
