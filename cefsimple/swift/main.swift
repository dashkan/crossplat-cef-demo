import Cocoa

// Create the CefAppProtocol-conforming NSApplication FIRST,
// before any other NSApp reference.
let app = CefApplication.shared

// Compute path to local HTML in app bundle.
let resourcePath = Bundle.main.resourcePath ?? ""
let htmlPath = resourcePath + "/index.html"
let fileURL = URL(fileURLWithPath: htmlPath).absoluteString

// Initialize CEF with external message loop.
guard CEFBridge.initialize(withURL: fileURL) else {
    print("Failed to initialize CEF")
    exit(1)
}

// Set up the app delegate (manages window + SwiftUI + CEF message loop).
let delegate = AppDelegate()
app.delegate = delegate

// Run the application.
app.run()
