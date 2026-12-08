cmake_minimum_required(VERSION 3.15)
project(bassliner VERSION 0.1.0 LANGUAGES C CXX)

# The finished plugin bundles are copied here after each build. The build
# directory keeps the intermediate files, the tests and the tools.
set(BASSLINER_OUTPUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/output" CACHE PATH
    "Directory that receives the finished VST3, CLAP, LV2 and Audio Unit bundles")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BASSLINER_BUILD_PLUGIN "Build the DPF plugin bundles" ON)
# The standalone programs are development tools: the plugin as a program, the
# preview for `just ui`, and the capture build for `just screenshots`. They
# need an audio backend on the build machine. A release build turns them off.
option(BASSLINER_BUILD_STANDALONE "Build the standalone, preview and capture programs" ON)
set(BASSLINER_DPF_DIR "" CACHE PATH "Existing DPF source tree; empty fetches the pinned revision")

if(BASSLINER_BUILD_PLUGIN)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)

    if(BASSLINER_DPF_DIR)
        if(NOT EXISTS "${BASSLINER_DPF_DIR}/CMakeLists.txt")
            message(FATAL_ERROR "BASSLINER_DPF_DIR does not contain a DPF source tree")
        endif()
        add_subdirectory("${BASSLINER_DPF_DIR}" "${CMAKE_BINARY_DIR}/_deps/dpf-build")
    else()
        include(FetchContent)
        FetchContent_Declare(
            dpf
            GIT_REPOSITORY https://github.com/DISTRHO/DPF.git
            GIT_TAG 4238e1c7f0351bbe488d79f0899c540543ac7583
            GIT_PROGRESS TRUE
        )
        set(FETCHCONTENT_UPDATES_DISCONNECTED ON)
        FetchContent_MakeAvailable(dpf)
        # The patches are text replacements. The macOS ones change files
        # that other platforms do not compile.
        execute_process(
            COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tools/patch_dpf.py"
                    "${DPF_ROOT_DIR}"
            RESULT_VARIABLE _patch_dpf_result
        )
        if(NOT _patch_dpf_result EQUAL 0)
            message(FATAL_ERROR "Failed to patch the DPF sources")
        endif()
    endif()

    # The pinned DPF CMake helper passes false options as generator-expression
    # strings, which makes CMake treat them as true during configuration. Create
    # the native UI target first so unused file-browser and WebView code is not
    # compiled into the plugin.
    dpf__add_dgl_opengl(TRUE FALSE FALSE)

    # On macOS, DGL's pugl.mm defines Objective-C classes whose names include
    # DISTRHO_MACOS_NAMESPACE_TIME (defaulting to __apple_build_version__).
    # Another DPF plugin in the same host, built with the same compiler, would
    # define the same class names. Compile pugl.mm with a prefix of this
    # plugin.
    if(APPLE)
        get_target_property(_dgl_sources dgl-opengl SOURCES)
        list(REMOVE_ITEM _dgl_sources "${DPF_ROOT_DIR}/dgl/src/pugl.mm")
        set_target_properties(dgl-opengl PROPERTIES SOURCES "${_dgl_sources}")

        dpf__add_static_library(dgl-pugl-bassliner STATIC
            "${DPF_ROOT_DIR}/dgl/src/pugl.mm")
        target_include_directories(dgl-pugl-bassliner PRIVATE
            "${DPF_ROOT_DIR}/dgl"
            "${DPF_ROOT_DIR}/dgl/src/pugl-upstream/include"
            "${OPENGL_INCLUDE_DIR}")
        target_compile_definitions(dgl-pugl-bassliner PRIVATE
            "GL_SILENCE_DEPRECATION"
            "DISTRHO_MACOS_NAMESPACE_TIME=Bassliner")
        target_link_libraries(dgl-pugl-bassliner PRIVATE
            dgl-opengl-definitions
            dgl-system-libs
            "${OPENGL_gl_LIBRARY}")
    endif()

    set(BASSLINER_UI_RESOURCE_DIR "${CMAKE_BINARY_DIR}/generated/bassliner-ui")
    set(BASSLINER_UI_RESOURCE_CPP
        "${BASSLINER_UI_RESOURCE_DIR}/BasslinerUIResources.cpp")
    set(BASSLINER_UI_RESOURCE_HPP
        "${BASSLINER_UI_RESOURCE_DIR}/BasslinerUIResources.hpp")
    add_custom_command(
        OUTPUT "${BASSLINER_UI_RESOURCE_CPP}" "${BASSLINER_UI_RESOURCE_HPP}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${BASSLINER_UI_RESOURCE_DIR}"
        COMMAND "${Python3_EXECUTABLE}"
                "${DPF_ROOT_DIR}/utils/res2c.py"
                BasslinerUIResources
                "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/runtime"
                "${BASSLINER_UI_RESOURCE_DIR}"
        DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/runtime/ui-regular.ttf"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/runtime/ui-bold.ttf"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/runtime/ui-mono.ttf"
            "${DPF_ROOT_DIR}/utils/res2c.py"
        VERBATIM
    )

    # One DPF plugin target with the sources and settings of Bassliner.
    function(bassliner_add_plugin name)
        dpf_add_plugin("${name}"
            TARGETS ${ARGN}
            FORCE_NATIVE_AUDIO_FALLBACK
            UI_TYPE opengl
            FILES_DSP
                plugin/BasslinerPlugin.cpp
            FILES_UI
                plugin/BasslinerUI.cpp
                "${BASSLINER_UI_RESOURCE_CPP}"
        )
        # DPF requires PUBLIC usage requirements so they reach every format target.
        target_include_directories("${name}" PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/plugin"
            "${CMAKE_CURRENT_SOURCE_DIR}/dsp"
            "${BASSLINER_UI_RESOURCE_DIR}"
        )
        if(APPLE)
            target_link_libraries("${name}-ui" PUBLIC dgl-pugl-bassliner)
        endif()
    endfunction()

    bassliner_add_plugin(Bassliner vst3 clap lv2 au)

    if(BASSLINER_BUILD_STANDALONE)
        # Audible native preview for `just ui`. It holds a key, so the
        # pattern plays with no MIDI input. The released formats never
        # compile that.
        bassliner_add_plugin(BasslinerPreview jack)
        target_compile_definitions(BasslinerPreview-dsp PRIVATE BASSLINER_PREVIEW=1)

        # Screenshot build for `just screenshots`. The UI writes each of its
        # states to an image file and quits. The target is silent.
        bassliner_add_plugin(BasslinerCapture jack)
        target_compile_definitions(BasslinerCapture-dsp PRIVATE
            BASSLINER_PREVIEW=1 BASSLINER_PREVIEW_SILENT=1)
        target_compile_definitions(BasslinerCapture-ui PRIVATE
            BASSLINER_UI_CAPTURE=1)
    endif()

    if(APPLE)
        find_program(BASSLINER_PLUTIL_EXECUTABLE plutil)
        find_program(BASSLINER_CODESIGN_EXECUTABLE codesign)
        if(NOT BASSLINER_PLUTIL_EXECUTABLE OR NOT BASSLINER_CODESIGN_EXECUTABLE)
            message(FATAL_ERROR "The macOS plugin build requires plutil and codesign")
        endif()
    endif()

    # Finish one plugin format after its link step and copy the result to
    # BASSLINER_OUTPUT_DIR. `format` is vst3, clap or au.
    #
    # On macOS every format is a bundle directory, and the bundle gets an
    # ad-hoc signature before the copy. DPF adds broad network and file access
    # to every generated Audio Unit plist. This plugin uses neither, so the
    # declaration is removed before signing. On other systems a VST3 is a
    # directory and a CLAP is one file.
    function(bassliner_finish_format name format)
        set(target "${name}-${format}")
        if(NOT TARGET "${target}")
            return()
        endif()
        if(format STREQUAL "au")
            set(extension "component")
        else()
            set(extension "${format}")
        endif()
        set(built "${CMAKE_BINARY_DIR}/bin/${name}.${extension}")
        set(finished "${BASSLINER_OUTPUT_DIR}/Bassliner.${extension}")

        if(APPLE)
            if(format STREQUAL "au")
                add_custom_command(TARGET "${target}" POST_BUILD
                    COMMAND "${BASSLINER_PLUTIL_EXECUTABLE}" -remove
                            AudioComponents.0.resourceUsage
                            "${built}/Contents/Info.plist"
                    VERBATIM
                )
            endif()
            add_custom_command(TARGET "${target}" POST_BUILD
                COMMAND "${BASSLINER_CODESIGN_EXECUTABLE}" --force --deep
                        --sign - --timestamp=none "${built}"
                VERBATIM
            )
        endif()

        if(APPLE OR format STREQUAL "vst3")
            add_custom_command(TARGET "${target}" POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E rm -rf "${finished}"
                COMMAND "${CMAKE_COMMAND}" -E copy_directory
                        "${built}" "${finished}"
                VERBATIM
            )
        else()
            add_custom_command(TARGET "${target}" POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E make_directory
                        "${BASSLINER_OUTPUT_DIR}"
                COMMAND "${CMAKE_COMMAND}" -E copy
                        "$<TARGET_FILE:${target}>" "${BASSLINER_OUTPUT_DIR}"
                VERBATIM
            )
        endif()
    endfunction()

    # An LV2 bundle is a directory with two binaries, the DSP module and the
    # UI module, and the Turtle files that DPF generates after the DSP module
    # links. Copy the directory when both modules are complete. The binaries
    # are plain shared libraries, so the bundle needs no signature of its own.
    function(bassliner_finish_lv2 name)
        if(NOT TARGET "${name}-lv2")
            return()
        endif()
        set(modules "${name}-lv2")
        if(TARGET "${name}-lv2-ui")
            list(APPEND modules "${name}-lv2-ui")
        endif()
        add_custom_target("${name}-lv2-output" ALL
            COMMAND "${CMAKE_COMMAND}" -E rm -rf
                    "${BASSLINER_OUTPUT_DIR}/${name}.lv2"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory
                    "${CMAKE_BINARY_DIR}/bin/${name}.lv2"
                    "${BASSLINER_OUTPUT_DIR}/${name}.lv2"
            DEPENDS ${modules}
            COMMENT "Copy ${name}.lv2 to the output directory"
            VERBATIM
        )
    endfunction()

    foreach(format vst3 clap au)
        bassliner_finish_format(Bassliner "${format}")
    endforeach()
    bassliner_finish_lv2(Bassliner)
endif()

include(CTest)
if(BUILD_TESTING)
    # One test program per area. None of them needs DPF.
    foreach(area oscillator wavetable filter envelope drive delay lfo pattern
            sequencer dsp parameter preset ui_model)
        add_executable("bassliner-${area}-test" "tests/${area}_test.cpp")
        target_include_directories("bassliner-${area}-test" PRIVATE plugin dsp tests)
        add_test(NAME "bassliner-${area}" COMMAND "bassliner-${area}-test")
    endforeach()
endif()
