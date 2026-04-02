---
name: User development setup and preferences
description: Ashkan's dev environment - macOS ARM + Windows ARM VM, prefers native UIs, CMake builds, hates PowerShell
type: user
---

- Develops on macOS Apple Silicon
- Windows 11 ARM64 VM via UTM (no nested virtualization / no WSL)
- VS 2026 Community (v18) on Windows
- Building cross-platform native apps: SwiftUI on macOS, WinUI 3 (XAML) on Windows
- Native Xcode project for macOS app, native VS project for Windows app, CMake for shared C++ core
- Plans to use CEF for embedded browser (not WebView2, not Electron) — needs direct native C++↔JS bindings without Node.js IPC
- App concept: native outer shell (tabs, property inspectors, menus) with CEF viewport for HTML design canvas — like Google Web Designer but with native chrome per platform
- Prefers CMake + vcpkg for shared C++ code
- Strongly dislikes PowerShell
- SSH + pub key auth to Windows VM (`Host win` in ssh config)
- Uses 1Password SSH agent
- Has C++ and Win32 experience (10+ years ago), .NET/WPF/WinForms/XAML background
- Limited experience with Swift and Objective-C but picks things up quickly
- Prefers least resistance from frameworks, smoothest developer flow
- Target hardware: Apple Silicon Macs only (no Intel)
