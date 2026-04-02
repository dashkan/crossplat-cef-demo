---
name: CEF OSR UI integration patterns
description: How context menus, popups, select dropdowns, date pickers, and other UI elements work in CEF OSR mode with WinUI 3 native controls
type: reference
---

## Context Menus (Working)

CEF provides `CefContextMenuHandler::RunContextMenu` which gives:
- `CefMenuModel` — the full list of menu items CEF wants to show (Back, Forward, Copy, Paste, Print, View Source, etc.)
- `CefRunContextMenuCallback` — call `Continue(commandId)` to execute a command, `Cancel()` to dismiss
- `CefContextMenuParams` — info about what was right-clicked (link URL, image URL, selection text, etc.)

### Implementation pattern:
1. Override `RunContextMenu`, return `true` to suppress CEF's popup
2. Extract items from `CefMenuModel` (label, command ID, enabled state, separators)
3. Strip `&` accelerator prefixes from labels (Win32 convention, not needed in WinUI)
4. Build a native WinUI `MenuFlyout` with `MenuFlyoutItem` for each item
5. On click, execute the command

### Command execution:
`CefRunContextMenuCallback::Continue()` does NOT reliably execute commands in OSR mode.
Must execute directly:

```cpp
switch (command_id) {
  // Editing — on CefFrame
  case MENU_ID_COPY:       frame->Copy(); break;
  case MENU_ID_CUT:        frame->Cut(); break;
  case MENU_ID_PASTE:      frame->Paste(); break;
  case MENU_ID_SELECT_ALL: frame->SelectAll(); break;
  case MENU_ID_UNDO:       frame->Undo(); break;
  case MENU_ID_REDO:       frame->Redo(); break;

  // Navigation — on CefBrowser / CefBrowserHost
  case MENU_ID_BACK:        browser->GoBack(); break;
  case MENU_ID_FORWARD:     browser->GoForward(); break;
  case MENU_ID_PRINT:       host->Print(); break;
  case MENU_ID_VIEW_SOURCE: frame->ViewSource(); break;
}
```

### WinUI gotcha:
`MenuFlyout` must be stored as a member variable (`m_contextMenu`). If it's a local variable, the flyout items lose their click handlers before the user can interact.

---

## Popups / Form Controls in OSR

### How Chromium handles different form elements internally:

| HTML Element | Chromium Internal | OSR Mechanism | PET_POPUP? |
|---|---|---|---|
| `<select>` | `ChromeClient::OpenPopupMenu()` | Popup widget | **Yes** |
| `<datalist>` | `ChromeClient::OpenTextDataListChooser()` | PagePopup | No |
| `<input type="date/time">` | `ChromeClient::OpenDateTimeChooser()` | PagePopup / platform | No |
| `<input type="color">` | `ChromeClient::OpenColorChooser()` | Platform dialog | No |
| Autocomplete/autofill | Internal suggestions | PagePopup | No |

**Key finding:** Only `<select>` dropdowns trigger `PET_POPUP` (OnPopupShow/OnPopupSize/OnPaint). All other form popups use different Chromium-internal mechanisms that may not render at all in OSR mode.

### PET_POPUP has no type information
When `OnPopupShow(true)` fires, there is no API to determine what triggered it. The callback provides only a boolean (show/hide) and a rect (position/size). `OnPaint(PET_POPUP)` provides only a BGRA bitmap buffer. No element context.

### Approach 1: Composite PET_POPUP bitmap (simplest, select only)
- Handle `OnPopupShow`, `OnPopupSize`, and `OnPaint(PET_POPUP)` in the render handler
- Maintain a second bitmap for the popup
- Composite popup bitmap on top of main view bitmap at the popup rect position
- When `PET_VIEW` arrives while popup is active, call `browser->GetHost()->Invalidate(PET_POPUP)` to keep popup rendering in sync
- Looks exactly like Chrome's dropdown
- Only works for `<select>` — other popup types won't reach this path

### Approach 2: JS interception + native controls (any element type)
- Inject JS that intercepts `mousedown`/`focus` on `<select>`, `<input type="date">`, etc.
- Call `event.preventDefault()` to block the native/CEF popup
- Extract element data (options list, current value, min/max for dates, etc.) via JS
- Send to native via CefProcessMessage IPC or `window.native.*` binding
- Show native WinUI control (ComboBox, DatePicker, ColorPicker, etc.)
- Set selected value back via JS
- Full native look, works for all element types
- More implementation work, need per-element-type handling

### Approach 3: Custom HTML controls (design tool specific)
- Since the HTML canvas is controlled content, use custom HTML/CSS/JS controls instead of native `<select>`, `<input type="date">`, etc.
- Avoids the popup problem entirely
- Consistent cross-platform appearance
- Most practical for a design tool where you control the HTML

### Recommendation for design tool
Approach 3 for tool UI (property panels, inspectors — use custom HTML controls).
Approach 1 (PET_POPUP compositing) as fallback for any `<select>` in user content.
Approach 2 if native pickers are needed for specific inputs.

---

## Cursor Changes (Working)

WinUI 3 overrides Win32 `SetCursor()` calls — the standard Win32 approach does not work.

### Solution: Subclass the hosting Grid
- Create `CefHostGrid` extending `Microsoft.UI.Xaml.Controls.Grid`
- Expose `SetCursorShape(InputSystemCursorShape shape)` which calls `ProtectedCursor()`
- `ProtectedCursor` is a protected member on UIElement — only accessible from subclasses
- Include `CefHostGrid.h` in `pch.h` so `XamlTypeInfo.g.cpp` can find it

### CEF cursor callback:
- `CefDisplayHandler::OnCursorChange` receives `cef_cursor_type_t` (CT_POINTER, CT_IBEAM, CT_HAND, etc.)
- Map to `InputSystemCursorShape` (Arrow, IBeam, Hand, etc.)
- Dispatch to WinUI UI thread, call `CefHostGrid::SetCursorShape()`

### CEF cursor handle note:
`OnCursorChange` also provides an `HCURSOR` native handle. On Windows, this handle can become invalid after the callback returns. If using it directly, `CopyCursor()` is required. Not needed if using the `cef_cursor_type_t` enum approach.

---

## Input Forwarding Summary (Working)

| Input | WinUI Event | CEF API |
|---|---|---|
| Mouse click | `PointerPressed/Released` | `SendMouseClickEvent` |
| Mouse move | `PointerMoved` | `SendMouseMoveEvent` |
| Mouse wheel | `PointerWheelChanged` | `SendMouseWheelEvent` |
| Double-click | `DoubleTapped` | `SendMouseClickEvent(clickCount=2)` |
| Key down/up | `KeyDown/KeyUp` (via AddHandler) | `SendKeyEvent(KEYEVENT_RAWKEYDOWN/KEYEVENT_KEYUP)` |
| Character | `ToUnicode()` from KeyDown | `SendKeyEvent(KEYEVENT_CHAR)` |
| Modifiers | `GetKeyState()` per-event | `CefMouseEvent.modifiers` / `CefKeyEvent.modifiers` |
| Focus | `GotFocus/LostFocus` | `CefBrowserHost::SetFocus()` |
| Right-click release | `PointerUpdateKind::RightButtonReleased` | `SendMouseClickEvent(MBT_RIGHT, up=true)` |

### Gotchas:
- WinUI `CharacterReceived` event does NOT fire reliably — use `ToUnicode()` from KeyDown instead
- `PointerReleased` doesn't tell you which button directly — check `PointerUpdateKind`
- Keyboard handlers must be registered with `AddHandler(handledEventsToo: true)` to receive events XAML would otherwise swallow
- `GetKeyState()` gives real-time modifier state for both mouse and keyboard events
- Must call `SetFocus(true)` in `OnAfterCreated` for cursor changes to work

---

## What All Major CEF Wrappers Do

CefSharp (WPF), JCEF (JetBrains), cefpython — they all:
- Composite PET_POPUP bitmap on top of PET_VIEW
- None create native OS controls for select/datalist/date pickers
- None have solved the "identify popup type" problem
