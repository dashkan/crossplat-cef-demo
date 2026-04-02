---
name: Cross-platform macOS/Windows build workflow
description: How to build C++ projects targeting macOS (Cocoa/ObjC++) and Windows (WinUI 3/XAML + C++) using CMake, mutagen sync, and SSH to a Windows VM. Includes proven CMake+XAML integration pattern.
type: reference
---

## Overview
User develops on macOS, syncs to a Windows 11 ARM VM (UTM) via mutagen, builds both platforms in parallel. CMake drives everything — generates Xcode on macOS, VS solutions on Windows.

## Architecture (proven working)
- **Shared core**: C++ static library built by CMake on both platforms
- **macOS app**: Cocoa + ObjC++ (`.mm`), CMake with Ninja generator
- **Windows app**: WinUI 3 + XAML + C++/WinRT, CMake with VS generator. XAML compilation handled by MSBuild via NuGet targets.
- **CEF**: Planned for embedded HTML design view (not WebView2, not Electron)

## CMake + WinUI 3 XAML Integration (key learnings)

**Reference implementation**: https://github.com/fredemmott/cmake-cpp-winrt-winui3

**Required files**:
- `.idl` files alongside each `.xaml` file — App.idl should be an **empty namespace**, not a runtimeclass declaration
- `Directory.Build.props` — sets `RuntimeIdentifiers` and `NuGetTargetMoniker`
- `Directory.Build.targets` — clears MIDL OutputDirectory (CMake bug), adds `module.g.cpp` to compilation
- Both `.props` and `.targets` must be in a **subdirectory**, NOT the project root — MSBuild walks up from build dir and will break CMake's compiler detection if found at root. Use `configure_file()` to copy them to the build dir.

**Critical CMake properties for WinUI 3 target**:
```cmake
set_target_properties(demo PROPERTIES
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
```

**NuGet packages needed**:
```cmake
set_property(TARGET demo PROPERTY VS_PACKAGE_REFERENCES
    "Microsoft.Windows.CppWinRT_2.0.240405.15"
    "Microsoft.WindowsAppSDK_1.7.250401001"
    "Microsoft.Windows.SDK.BuildTools_10.0.26100.1742"
)
```

**XAML file types**:
```cmake
set_property(SOURCE App.xaml PROPERTY VS_XAML_TYPE "ApplicationDefinition")
# Other .xaml files default to "Page"
```

**IDL/XAML dependency wiring** (from fredemmott — required for `module.g.cpp` to include correct headers):
```cmake
get_target_property(SOURCES demo SOURCES)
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
```

**Directory.Build.targets** (conditional on target name to avoid affecting core lib):
```xml
<Project>
  <ItemGroup Condition="'$(ProjectName)' == 'demo'">
    <ClCompile Include="$(GeneratedFilesDir)module.g.cpp" />
  </ItemGroup>
  <ItemDefinitionGroup Condition="'$(ProjectName)' == 'demo'">
    <Midl><OutputDirectory /></Midl>
  </ItemDefinitionGroup>
</Project>
```

**Directory.Build.props** (also conditional):
```xml
<Project>
  <PropertyGroup Condition="'$(ProjectName)' == 'demo'">
    <RuntimeIdentifiers>win10-arm64;win10-x64</RuntimeIdentifiers>
    <NuGetTargetMoniker>native,Version=v0.0</NuGetTargetMoniker>
  </PropertyGroup>
</Project>
```

## Key gotchas (XAML-specific)
- `App.idl` must be an **empty namespace block**, NOT a runtimeclass. Declaring App as a runtimeclass generates `App.g.cpp` with a factory function that causes double-namespace resolution errors.
- `App.xaml.cpp` should NOT include `App.g.cpp`. Other windows (MainWindow, etc.) SHOULD include their `.g.cpp`.
- `Directory.Build.props/targets` at the project root breaks CMake compiler detection. Keep them in a subdirectory and `configure_file()` to build dir.
- `ApplicationType "Windows Store"` is required for MIDL to find Windows metadata, but `AppContainerApplication false` prevents UWP toolset errors.
- Pure programmatic WinUI 3 (no XAML files) works for basic controls but NOT for MenuBar or anything needing `XamlControlsResources`.
- Always `mutagen sync flush` before building remotely.

## Machines
- **macOS (local)**: Apple Silicon, clang, CMake + Ninja
- **Windows (SSH host `win`)**: ARM64, VS 2026 (v18), MSVC 19.50, CMake + Ninja, Windows SDK 10.0.26100.0

## Windows SSH setup
- SSH config entry: `Host win` at `192.168.64.4`, user `ashkan`
- Auth via 1Password SSH agent
- `~/.bashrc` on win has:
  - `gcloud()` wrapper: auto-adds `--no-launch-browser` over SSH for `auth|init` commands
  - `msvc()` function: loads MSVC environment on demand. Usage: `msvc arm64` or `msvc amd64`. Uses `~/msvc_env.bat` helper.
- `~/bash_completion.d/gcloud.bash`: custom gcloud completions using `os.dup2(1, 8)` workaround

## Mutagen sync
```bash
mutagen sync create /path/to/project win:~/remote-project-name \
  --name=session-name \
  --ignore="build*" --ignore=".git" --ignore=".claude" \
  --ignore="*.o" --ignore="*.obj" --ignore="*.a" --ignore="*.lib" --ignore="*.exe"

# ALWAYS flush before remote build
mutagen sync flush session-name
```

## Build commands
**macOS**: `cd build-macos && cmake -G Ninja .. && ninja`
**Windows ARM64**: `ssh win 'cd ~/project/build-win-arm64 && cmake -G "Visual Studio 18 2026" -A ARM64 .. && cmake --build . --config Release'`
**Windows x64**: same but `-A x64`
