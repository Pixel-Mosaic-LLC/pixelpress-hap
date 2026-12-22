cmake_minimum_required(VERSION 3.12.0 FATAL_ERROR)
project(AfterEffectsPlugin)

add_definitions(-DCODEC_NAME_WITH_HEX_SIZE_PREFIX=${Foundation_CODEC_NAME_WITH_HEX_SIZE_PREFIX})

# this is the one we will install
add_library(AfterEffectsPlugin MODULE)

if (WIN32)
    set(${PROJECT_NAME}_OUTPUT_NAME "${Foundation_CODEC_NAME}Plugin")
elseif (APPLE)
# macOS plugins have a common extension, so identify the host in the name
    set(${PROJECT_NAME}_OUTPUT_NAME "${Foundation_CODEC_NAME}AfterEffectsPlugin")
endif()

target_sources(AfterEffectsPlugin
    PRIVATE
        output_module.cpp
        output_module.cpp
        output_module.h
        output_module.cpp
        ui.h
        $<$<PLATFORM_ID:Windows>:win/output_module.rc>
        $<$<PLATFORM_ID:Windows>:win/output_module.rc>
        $<$<PLATFORM_ID:Windows>:win/output_module_temp.rc>
        $<$<PLATFORM_ID:Windows>:win/resource.h>
        $<$<PLATFORM_ID:Windows>:win/ui.cpp>
        $<$<PLATFORM_ID:Darwin>:mac/ui.mm>
        $<$<PLATFORM_ID:Darwin>:mac/FNDControlViewController.m>
        $<$<PLATFORM_ID:Darwin>:mac/FNDObjC.h>
        $<$<PLATFORM_ID:Darwin>:mac/FNDControlViewController.h>
        $<$<PLATFORM_ID:Darwin>:mac/PkgInfo>
        $<$<PLATFORM_ID:Darwin>:${CMAKE_BINARY_DIR}/${${PROJECT_NAME}_OUTPUT_NAME}.rsrc>
)

if (NOT DEFINED Foundation_IDENTIFIER_PREFIX)
    message(FATAL_ERROR "Parent must define Foundation_IDENTIFIER_PREFIX")
endif ()
if (NOT DEFINED Foundation_CODEC_NAME)
    message(FATAL_ERROR "Parent must define Foundation_CODEC_NAME")
endif ()
if (NOT DEFINED Foundation_CC_PLUGIN_INSTALL_DESTINATION)
    message(FATAL_ERROR "Parent must define Foundation_CC_PLUGIN_INSTALL_DESTINATION")
endif ()
if (NOT DEFINED Foundation_OBJC_PREFIX)
string(RANDOM LENGTH 5 ALPHABET ABCDEFGHIJKLMNOPQRSTUVWXYZ
        Foundation_OBJC_PREFIX)
endif ()

set(${PROJECT_NAME}_OSX_BUNDLE_IDENTIFIER ${Foundation_IDENTIFIER_PREFIX}.aex)

if (APPLE)
    set_property(SOURCE mac/ui.mm mac/FNDControlViewController.m
                    APPEND_STRING
                    PROPERTY COMPILE_FLAGS "-fobjc-arc"
    )
    set_property(SOURCE mac/ui.mm mac/FNDControlViewController.m
                    APPEND
                    PROPERTY COMPILE_DEFINITIONS FOUNDATION_OBJC_PREFIX=${Foundation_OBJC_PREFIX} FOUNDATION_MACOSX_BUNDLE_GUI_IDENTIFIER=@\"${${PROJECT_NAME}_OSX_BUNDLE_IDENTIFIER}\"
    )
# Required for AE to load the plugin at all
    set_source_files_properties(mac/PkgInfo
                                PROPERTIES MACOSX_PACKAGE_LOCATION ""
    )
endif (APPLE)

find_library(AppKit AppKit)

target_link_libraries(AfterEffectsPlugin
    PRIVATE
        AdobeAfterEffectsSdk
        AdobeShared
        Codec
        CodecRegistration
        CodecFoundationSession
        nlohmann_json::nlohmann_json
        $<$<PLATFORM_ID:Windows>:StackWalker>
        $<$<PLATFORM_ID:Darwin>:${AppKit}>
)

# Include the ffmpeg headers
target_include_directories(AfterEffectsPlugin
    PRIVATE
)

set_target_properties(AfterEffectsPlugin
        PROPERTIES
            OUTPUT_NAME "${${PROJECT_NAME}_OUTPUT_NAME}"
)

if (WIN32)
    set_target_properties(AfterEffectsPlugin
        PROPERTIES
            SUFFIX ".aex"
            PREFIX ""
    )
endif(WIN32)
if (MINGW)
    # resource strings for windres (win/resource.h): it can't join "a" "b" like Microsoft's rc, and
    # defines with spaces don't survive its command line, so they come from a generated header
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/rc_strings.h
"#define FOUNDATION_RC_CAPTION \"${Foundation_CODEC_NAME} Options\"
#define FOUNDATION_RC_DESCRIPTION \"AfterEffects output module to export ${Foundation_CODEC_NAME}\\0\"
#define FOUNDATION_RC_INTERNAL_NAME \"${Foundation_CODEC_NAME}AfterEffectsPlugin\\0\"
#define FOUNDATION_RC_ORIGINAL_FILENAME \"${Foundation_CODEC_NAME}AEXPlugin.aex\\0\"
#define FOUNDATION_RC_PRODUCT_NAME \"${Foundation_CODEC_NAME}\\0\"
#undef CODEC_NAME_WITH_HEX_SIZE_PREFIX
#define CODEC_NAME_WITH_HEX_SIZE_PREFIX ${Foundation_CODEC_NAME_WITH_HEX_SIZE_PREFIX}
")
    target_include_directories(AfterEffectsPlugin PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
endif()

# 1.7.1: pp_version_rc.h (Windows file version) and the Mac bundle's version / copyright
target_include_directories(AfterEffectsPlugin PRIVATE ${CMAKE_BINARY_DIR})
set_target_properties(AfterEffectsPlugin PROPERTIES
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PIXELPRESS_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PIXELPRESS_VERSION}"
    MACOSX_BUNDLE_LONG_VERSION_STRING "PixelPress HAP ${PIXELPRESS_VERSION}"
    MACOSX_BUNDLE_COPYRIGHT "${PIXELPRESS_COPYRIGHT}")

if (APPLE)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/mac/SettingsViewController.xib.in ${CMAKE_BINARY_DIR}/SettingsViewController.xib)
endif (APPLE)

if (APPLE AND NOT XCODE)
    target_sources(AfterEffectsPlugin
        PRIVATE
            ${CMAKE_BINARY_DIR}/SettingsViewController.nib)

    find_program(APPLE_IBTOOL ibtool)
    if (APPLE_IBTOOL)
        add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/SettingsViewController.nib
                            COMMAND ${APPLE_IBTOOL} --errors --warnings --notices --module "${PROJECT_NAME}" --target-device mac --output-format "human-readable-text" --compile "${CMAKE_BINARY_DIR}/SettingsViewController.nib" "${CMAKE_BINARY_DIR}/SettingsViewController.xib"
                            COMMENT "Creating macOS interface file"
                            DEPENDS ${CMAKE_BINARY_DIR}/SettingsViewController.xib
                            VERBATIM)
    else ()
        message(FATAL_ERROR "Can't find ibtool to build macOS interface file.")
    endif ()
elseif (APPLE)
    target_sources(AfterEffectsPlugin
        PRIVATE
            ${CMAKE_BINARY_DIR}/SettingsViewController.xib)
endif ()

if (APPLE)
    find_program(APPLE_RESOURCE Rez)
    # Current AE SDKs' AEConfig.h stops with "unrecognized AE processor" unless the
    # target CPU macro is defined; Rez doesn't define one itself.
    # CMake 4 no longer fills in CMAKE_OSX_SYSROOT; an empty -isysroot makes Rez
    # swallow the following "-i" and lose the SDK header path.
    set(FOUNDATION_REZ_SYSROOT "${CMAKE_OSX_SYSROOT}")
    if (NOT IS_DIRECTORY "${FOUNDATION_REZ_SYSROOT}")
        execute_process(COMMAND xcrun --sdk macosx --show-sdk-path
                        OUTPUT_VARIABLE FOUNDATION_REZ_SYSROOT OUTPUT_STRIP_TRAILING_WHITESPACE)
    endif ()
    if (CMAKE_OSX_ARCHITECTURES MATCHES "arm64")
        set(FOUNDATION_REZ_ARCH_DEFINE __arm64__)
    else ()
        set(FOUNDATION_REZ_ARCH_DEFINE __x86_64__)
    endif ()
    if (APPLE_RESOURCE)
        add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/${${PROJECT_NAME}_OUTPUT_NAME}.rsrc
                            COMMAND ${APPLE_RESOURCE} ${CMAKE_CURRENT_SOURCE_DIR}/output_module.r -define __MACH__ -define ${FOUNDATION_REZ_ARCH_DEFINE} -define CODEC_NAME="${Foundation_CODEC_NAME}" $<$<BOOL:${CMAKE_OSX_ARCHITECTURES}>:-arch> $<$<BOOL:${CMAKE_OSX_ARCHITECTURES}>:${CMAKE_OSX_ARCHITECTURES}> -useDF -isysroot ${FOUNDATION_REZ_SYSROOT} -i "$<JOIN:$<TARGET_PROPERTY:AdobeAfterEffectsSdk,INTERFACE_INCLUDE_DIRECTORIES>,;-i;>" -o ${CMAKE_BINARY_DIR}/${${PROJECT_NAME}_OUTPUT_NAME}.rsrc
                            COMMENT "Creating macOS resource file"
                            DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/output_module.r AdobeAfterEffectsSdk
                            VERBATIM
                            COMMAND_EXPAND_LISTS)
    else (APPLE_RESOURCE)
        message(FATAL_ERROR "Can't find Rez to build macOS resource file.")
    endif (APPLE_RESOURCE)
endif (APPLE)

set_target_properties(AfterEffectsPlugin
    PROPERTIES
	    BUNDLE TRUE
	    MACOSX_BUNDLE_GUI_IDENTIFIER ${${PROJECT_NAME}_OSX_BUNDLE_IDENTIFIER}
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/mac/MacOSXBundleInfo.plist.in
)
if (APPLE)
# These could be a RESOURCE property on the target, however CMake gives a misleading warning about RESOURCE properties
    set_source_files_properties(
        ${CMAKE_BINARY_DIR}/${${PROJECT_NAME}_OUTPUT_NAME}.rsrc
        PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    if (XCODE)
        set_source_files_properties(
            ${CMAKE_BINARY_DIR}/SettingsViewController.xib
            PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    else (XCODE)
        set_source_files_properties(
            ${CMAKE_BINARY_DIR}/SettingsViewController.nib
            PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    endif (XCODE)
endif (APPLE)

install(
  TARGETS AfterEffectsPlugin
  RUNTIME
  BUNDLE DESTINATION ${Foundation_CC_PLUGIN_INSTALL_DESTINATION}
  LIBRARY DESTINATION ${Foundation_CC_PLUGIN_INSTALL_DESTINATION}
  COMPONENT plugin
)
