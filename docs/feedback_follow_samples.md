---
name: Follow reference implementations exactly
description: When integrating complex frameworks (CEF, WinUI 3), replicate working sample code exactly before customizing
type: feedback
---

When integrating complex frameworks like CEF or WinUI 3, FOLLOW THE OFFICIAL SAMPLE CODE EXACTLY first. Do not deviate, guess, or "simplify" until the sample works.

**Why:** Multiple failed attempts at CEF macOS integration because I kept deviating from the cefsimple sample — wrong message loop setup, wrong library loading, wrong browser creation location, ObjC in header files. Same happened with WinUI 3 XAML — only worked when we matched fredemmott's reference exactly.

**How to apply:**
1. Find the official sample/reference (cefsimple, fredemmott/cmake-cpp-winrt-winui3, etc.)
2. Clone it and verify it builds on the target machine first
3. Replicate the structure exactly in our project
4. Only customize AFTER the baseline works
5. When something doesn't work, diff against the reference — don't add more guesses
