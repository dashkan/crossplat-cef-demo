cmake_minimum_required(VERSION 3.23)

# Swift is only used on macOS.
if(APPLE)
    project(cefsimple LANGUAGES C CXX Swift)
else()
    project(cefsimple LANGUAGES C CXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ============================================================
# CEF Setup
# ============================================================
set(CEF_VERSION "146.0.9+g3ca6a87+chromium-146.0.7680.165")

if(APPLE)
    set(CEF_PLATFORM "macosarm64")
elseif(WIN32)
    if(CMAKE_GENERATOR_PLATFORM STREQUAL "ARM64" OR CMAKE_SYSTEM_PROCESSOR STREQUAL "ARM64")
        set(CEF_PLATFORM "windowsarm64")
    else()
        set(CEF_PLATFORM "windows64")
    endif()
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cef/cmake")
include(DownloadCEF)
DownloadCEF("${CEF_PLATFORM}" "${CEF_VERSION}" "${CMAKE_SOURCE_DIR}/third_party/cef")

# Add CEF cmake modules
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)

# Build libcef_dll_wrapper
add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)

# Determine the target output directory.
SET_CEF_TARGET_OUT_DIR()


# ============================================================
# macOS: CEF + SwiftUI
# ============================================================

if(OS_MAC)
    set(CEF_TARGET "cefsimple")
    set(CEF_HELPER_TARGET "cefsimple_Helper")
    set(CEF_HELPER_OUTPUT_NAME "cefsimple Helper")

    set(CEF_APP "${CEF_TARGET_OUT_DIR}/${CEF_TARGET}.app")
    set(EXECUTABLE_NAME "${CEF_TARGET}")
    set(PRODUCT_NAME "${CEF_TARGET}")

    # Obj-C++ bridge library (wraps CEF for Swift consumption)
    add_library(cef_bridge STATIC
        cefsimple/bridge/CefApplication.mm
        cefsimple/bridge/CEFBridge.mm
        cefsimple/simple_app.cc
        cefsimple/simple_handler.cc
        cefsimple/simple_handler_mac.mm
    )
    SET_LIBRARY_TARGET_PROPERTIES(cef_bridge)
    target_link_libraries(cef_bridge PUBLIC libcef_dll_wrapper ${CEF_STANDARD_LIBS})
    target_include_directories(cef_bridge PUBLIC
        "${CMAKE_SOURCE_DIR}"
        "${CMAKE_SOURCE_DIR}/cefsimple/bridge"
    )

    # Swift executable (SwiftUI app)
    add_executable(${CEF_TARGET} MACOSX_BUNDLE
        cefsimple/swift/main.swift
        cefsimple/swift/AppDelegate.swift
        cefsimple/swift/ContentView.swift
        cefsimple/swift/BrowserView.swift
    )
    target_link_libraries(${CEF_TARGET} PRIVATE cef_bridge)
    target_compile_options(${CEF_TARGET} PRIVATE
        "SHELL:-import-objc-header ${CMAKE_SOURCE_DIR}/cefsimple/Bridging-Header.h"
    )
    set_target_properties(${CEF_TARGET} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/cefsimple/mac/Info.plist.in
    )

    # Copy CEF framework into app bundle.
    COPY_MAC_FRAMEWORK("${CEF_TARGET}" "${CEF_BINARY_DIR}" "${CEF_APP}")

    # Copy HTML resources into app bundle.
    add_custom_command(TARGET ${CEF_TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_SOURCE_DIR}/resources"
                "${CEF_APP}/Contents/Resources"
    )

    # Helper app bundles (renderer with JS bindings)
    set(CEFSIMPLE_HELPER_SRCS
        cefsimple/helper_mac.mm
        cefsimple/renderer_app.cc
    )

    foreach(_suffix_list ${CEF_HELPER_APP_SUFFIXES})
        string(REPLACE ":" ";" _suffix_list ${_suffix_list})
        list(GET _suffix_list 0 _name_suffix)
        list(GET _suffix_list 1 _target_suffix)
        list(GET _suffix_list 2 _plist_suffix)

        set(_helper_target "${CEF_HELPER_TARGET}${_target_suffix}")
        set(_helper_output_name "${CEF_HELPER_OUTPUT_NAME}${_name_suffix}")

        set(_helper_info_plist "${CMAKE_CURRENT_BINARY_DIR}/helper-Info${_target_suffix}.plist")
        file(READ "${CMAKE_SOURCE_DIR}/cefsimple/mac/helper-Info.plist.in" _plist_contents)
        string(REPLACE "\${EXECUTABLE_NAME}" "${_helper_output_name}" _plist_contents ${_plist_contents})
        string(REPLACE "\${PRODUCT_NAME}" "${_helper_output_name}" _plist_contents ${_plist_contents})
        string(REPLACE "\${BUNDLE_ID_SUFFIX}" "${_plist_suffix}" _plist_contents ${_plist_contents})
        file(WRITE ${_helper_info_plist} ${_plist_contents})

        add_executable(${_helper_target} MACOSX_BUNDLE ${CEFSIMPLE_HELPER_SRCS})
        SET_EXECUTABLE_TARGET_PROPERTIES(${_helper_target})
        add_dependencies(${_helper_target} libcef_dll_wrapper)
        target_link_libraries(${_helper_target} libcef_dll_wrapper ${CEF_STANDARD_LIBS})
        target_include_directories(${_helper_target} PRIVATE "${CMAKE_SOURCE_DIR}")
        set_target_properties(${_helper_target} PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST ${_helper_info_plist}
            OUTPUT_NAME ${_helper_output_name}
        )

        add_dependencies(${CEF_TARGET} "${_helper_target}")

        add_custom_command(
            TARGET ${CEF_TARGET}
            POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${CEF_TARGET_OUT_DIR}/${_helper_output_name}.app"
                    "${CEF_APP}/Contents/Frameworks/${_helper_output_name}.app"
            VERBATIM
        )
    endforeach()

    # Ad-hoc codesign to prevent keychain prompts.
    add_custom_command(TARGET ${CEF_TARGET} POST_BUILD
        COMMAND codesign --force --deep --sign - "${CEF_APP}"
        COMMENT "Ad-hoc signing cefsimple.app..."
    )
endif()


# ============================================================
# Windows: CEF + WinUI 3
# ============================================================

if(OS_WINDOWS)
    option(USE_SHARED_TEXTURES "Use D3D11 shared textures instead of software OnPaint" ON)

    set(CEF_TARGET "demo")

    # Logical target for linking libcef.
    ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG}" "${CEF_LIB_RELEASE}")

    # ----------------------------------------------------------
    # CEF bridge library (compiled without C++/WinRT exceptions)
    # ----------------------------------------------------------
    add_library(cef_bridge STATIC
        cefsimple/bridge/CEFBridgeWin.cpp
        cefsimple/simple_app.cc
        cefsimple/simple_handler.cc
        cefsimple/simple_handler_win.cpp
        cefsimple/osr_render_handler.cc
        cefsimple/osr_client.cc
    )
    SET_LIBRARY_TARGET_PROPERTIES(cef_bridge)
    target_link_libraries(cef_bridge PUBLIC libcef_dll_wrapper libcef_lib ${CEF_STANDARD_LIBS})
    target_include_directories(cef_bridge PUBLIC
        "${CMAKE_SOURCE_DIR}"
        "${CMAKE_SOURCE_DIR}/cefsimple/bridge"
    )
    # Generate PDBs in Release so we can debug our code without needing CEF debug builds.
    target_compile_options(cef_bridge PRIVATE "$<$<CONFIG:Release>:/Zi>")

    # ----------------------------------------------------------
    # WinUI 3 app (XAML + C++/WinRT + CEF bridge)
    # ----------------------------------------------------------

    # Copy Directory.Build.props/.targets to the build dir.
    configure_file(
        "${CMAKE_SOURCE_DIR}/platform/windows/Directory.Build.props"
        "${CMAKE_BINARY_DIR}/Directory.Build.props" COPYONLY)
    configure_file(
        "${CMAKE_SOURCE_DIR}/platform/windows/Directory.Build.targets"
        "${CMAKE_BINARY_DIR}/Directory.Build.targets" COPYONLY)

    add_executable(${CEF_TARGET} WIN32
        platform/windows/App.xaml
        platform/windows/App.idl
        platform/windows/App.xaml.h
        platform/windows/App.xaml.cpp
        platform/windows/MainWindow.xaml
        platform/windows/MainWindow.idl
        platform/windows/MainWindow.xaml.h
        platform/windows/MainWindow.xaml.cpp
        platform/windows/CefHostGrid.idl
        platform/windows/CefHostGrid.h
        platform/windows/CefHostGrid.cpp
        platform/windows/D3D11Renderer.h
        platform/windows/D3D11Renderer.cpp
        platform/windows/pch.h
    )

    target_link_libraries(${CEF_TARGET} PRIVATE cef_bridge)
    if(USE_SHARED_TEXTURES)
        target_compile_definitions(${CEF_TARGET} PRIVATE USE_SHARED_TEXTURES=1)
        target_compile_definitions(cef_bridge PRIVATE USE_SHARED_TEXTURES=1)
    endif()
    target_include_directories(${CEF_TARGET} PRIVATE
        "${CMAKE_SOURCE_DIR}"
        "${CMAKE_SOURCE_DIR}/cefsimple/bridge"
        "${CMAKE_SOURCE_DIR}/platform/windows"
    )
    SET_EXECUTABLE_TARGET_PROPERTIES(${CEF_TARGET})
    target_compile_options(${CEF_TARGET} PRIVATE "$<$<CONFIG:Release>:/Zi>")
    target_link_options(${CEF_TARGET} PRIVATE "$<$<CONFIG:Release>:/DEBUG>")

    # XAML type settings.
    set_property(SOURCE platform/windows/App.xaml PROPERTY VS_XAML_TYPE "ApplicationDefinition")
    # MainWindow.xaml defaults to "Page".

    # WinUI 3 / C++/WinRT properties.
    set_target_properties(${CEF_TARGET} PROPERTIES
        VS_GLOBAL_RootNamespace "demo"
        VS_GLOBAL_AppContainerApplication "false"
        VS_GLOBAL_AppxPackage "false"
        VS_GLOBAL_CppWinRTOptimized "true"
        VS_GLOBAL_CppWinRTRootNamespaceAutoMerge "true"
        VS_GLOBAL_UseWinUI "true"
        VS_GLOBAL_ApplicationType "Windows Store"
        VS_GLOBAL_WindowsPackageType "None"
        VS_GLOBAL_EnablePreviewMsixTooling "true"
        VS_GLOBAL_WindowsAppSDKSelfContained "true"
    )

    # NuGet packages.
    set_property(TARGET ${CEF_TARGET} PROPERTY VS_PACKAGE_REFERENCES
        "Microsoft.Windows.CppWinRT_2.0.240405.15"
        "Microsoft.WindowsAppSDK_1.7.250401001"
        "Microsoft.Windows.SDK.BuildTools_10.0.26100.1742"
    )

    # Wire up IDL/XAML dependencies.
    get_target_property(SOURCES ${CEF_TARGET} SOURCES)
    foreach(SOURCE ${SOURCES})
        cmake_path(GET SOURCE EXTENSION LAST_ONLY EXTENSION)
        if(NOT "${EXTENSION}" STREQUAL ".idl")
            continue()
        endif()
        set(IDL_SOURCE "${SOURCE}")
        cmake_path(REMOVE_EXTENSION SOURCE LAST_ONLY OUTPUT_VARIABLE BASENAME)
        set(XAML_SOURCE "${BASENAME}.xaml")
        if("${XAML_SOURCE}" IN_LIST SOURCES)
            set_property(SOURCE "${IDL_SOURCE}" PROPERTY VS_SETTINGS
                "SubType=Code" "DependentUpon=${XAML_SOURCE}")
        else()
            set_property(SOURCE "${IDL_SOURCE}" PROPERTY VS_SETTINGS "SubType=Code")
        endif()
    endforeach()

    # Copy CEF binaries and resources to output.
    COPY_FILES("${CEF_TARGET}" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
    COPY_FILES("${CEF_TARGET}" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")

    # Copy HTML resources.
    add_custom_command(TARGET ${CEF_TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_SOURCE_DIR}/resources"
                "${CEF_TARGET_OUT_DIR}/resources"
    )

    # ----------------------------------------------------------
    # CEF subprocess (renderer with JS bindings)
    # ----------------------------------------------------------
    add_executable(cef_subprocess WIN32
        cefsimple/subprocess_win.cpp
        cefsimple/renderer_app.cc
    )
    SET_EXECUTABLE_TARGET_PROPERTIES(cef_subprocess)
    target_compile_options(cef_subprocess PRIVATE "$<$<CONFIG:Release>:/Zi>")
    target_link_options(cef_subprocess PRIVATE "$<$<CONFIG:Release>:/DEBUG>")
    add_dependencies(cef_subprocess libcef_dll_wrapper)
    target_link_libraries(cef_subprocess PRIVATE libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})
    target_include_directories(cef_subprocess PRIVATE "${CMAKE_SOURCE_DIR}")

    # Copy subprocess to output.
    add_custom_command(TARGET ${CEF_TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:cef_subprocess>"
                "${CEF_TARGET_OUT_DIR}/cef_subprocess.exe"
    )

    add_dependencies(${CEF_TARGET} cef_subprocess)
endif()
