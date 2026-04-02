---
name: Cross-platform code sharing strategy
description: How to maximize shared code between macOS (SwiftUI) and Windows (WinUI 3) — C++ core, CEF layer, UI patterns
type: reference
---

## Code Sharing Tiers

### Tier 1: Fully Shared (C++) — no platform code
- **Core business logic** — data models, algorithms, file formats, undo/redo
- **CEF integration** — `simple_app`, `simple_handler`, `renderer_app`, JS bindings
- **Document model** — the design canvas state, element tree, properties
- **Serialization** — save/load, export, import
- **CEF message routing** — `CefProcessMessage` between browser and renderer processes

These live in `core/` and `cefsimple/` with no `#ifdef` needed.

### Tier 2: Shared Logic, Thin Platform Adapter (C++ with platform bridge)
- **CEF browser management** — create, resize, navigate, input forwarding
  - macOS: `CEFBridge.mm` (Obj-C++ → Swift)
  - Windows: `CEFBridgeWin.cpp` (plain C++ → C++/WinRT)
  - Same API surface, different implementations (~200 lines each)
- **File dialogs, clipboard, drag-and-drop** — platform APIs but same interface
- **App lifecycle** — init CEF, message pump, shutdown

### Tier 3: Platform-Specific UI (SwiftUI / WinUI 3)
- **Window chrome** — menus, toolbars, tab bars
- **Property inspectors** — native controls for editing element properties
- **Panels/sidebars** — layers panel, assets panel, timeline

## Sharing UI Definitions

The native UI frameworks are different (SwiftUI vs WinUI 3/XAML), but you can share the **structure**:

### Option A: Shared UI Schema (Recommended)
Define your UI structure in a shared format (JSON, C++ structs, or a DSL) and have platform renderers consume it:

```cpp
// Shared: define what the inspector shows
struct PropertyPanel {
    std::string title;
    std::vector<PropertyGroup> groups;
};

struct PropertyGroup {
    std::string label;
    std::vector<Property> properties; // text field, slider, color picker, dropdown, etc.
};
```

- macOS: Swift reads the C++ struct → builds SwiftUI views
- Windows: C++/WinRT reads the same struct → builds WinUI XAML controls
- The C++ model is the source of truth; the UI is a projection of it

### Option B: HTML UI in CEF
For complex panels that don't need native feel (e.g., timeline, canvas overlays, node editors):
- Render them as HTML inside CEF
- Communicate with native via the JS binding layer (`window.native.*`)
- Shared across platforms for free
- Trade-off: loses native look/feel for those panels

### Option C: Hybrid (Best of Both)
- **Native shell**: menus, toolbar, tab bar, status bar — SwiftUI / WinUI
- **Native inspectors**: property panels with native controls — SwiftUI / WinUI
- **HTML panels**: timeline, node editor, canvas — CEF with shared HTML/JS/CSS
- **Shared C++ core**: document model, undo/redo, serialization

This matches the Google Web Designer architecture the app is modeled after.

## Maximizing C++ Sharing

### Pattern: C++ ViewModel
```
[C++ ViewModel] ←→ [Platform View]
```

The C++ layer owns the state and exposes it via a clean API. The platform layer is a thin view that reads state and sends user actions back:

```cpp
// Shared C++ — works on both platforms
class InspectorViewModel {
public:
    struct State {
        std::string selectedElementName;
        float x, y, width, height;
        std::string fillColor;
        // ...
    };

    State GetState() const;
    void SetPosition(float x, float y);
    void SetSize(float w, float h);
    void SetFillColor(const std::string& color);
};
```

macOS (Swift): reads `GetState()` via bridge, builds SwiftUI form
Windows (C++/WinRT): reads `GetState()` directly, builds WinUI controls

### Pattern: Command/Action Layer
Share all user actions as C++ commands:

```cpp
class Command {
public:
    virtual void Execute() = 0;
    virtual void Undo() = 0;
};

class MoveElementCommand : public Command { /* ... */ };
class ResizeElementCommand : public Command { /* ... */ };
```

Both platforms dispatch the same commands. Undo/redo stack is shared C++.

## What NOT to Share
- **Platform-specific UX patterns** — macOS has different menu conventions, keyboard shortcuts (Cmd vs Ctrl), window management than Windows
- **Native control styling** — don't fight the platform; let SwiftUI and WinUI handle theming
- **App lifecycle details** — `NSApplicationDelegate` vs WinUI `Application.OnLaunched` are fundamentally different

## File Organization
```
core/                    # Tier 1: fully shared C++
    document/            # Document model, element tree
    commands/            # Undo/redo command stack
    serialization/       # Save/load/export
    viewmodels/          # Shared ViewModels for UI panels
cefsimple/               # Tier 1-2: CEF integration
    bridge/              # Tier 2: platform-specific CEF bridges
    swift/               # macOS-specific Swift/SwiftUI
platform/
    macos/               # Tier 3: macOS-only UI
    windows/             # Tier 3: Windows-only UI
resources/               # Shared HTML/CSS/JS for CEF panels
```
