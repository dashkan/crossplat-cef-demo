import SwiftUI
import AppKit

/// Wraps the CEF browser NSView for use in SwiftUI.
struct BrowserView: NSViewRepresentable {
    func makeNSView(context: Context) -> NSView {
        let containerView = NSView()
        // Create the CEF browser as a child of this view.
        // Defer creation to next run loop tick so the view has a
        // valid frame from SwiftUI layout.
        DispatchQueue.main.async {
            CEFBridge.createBrowser(in: containerView)
        }
        return containerView
    }

    func updateNSView(_ nsView: NSView, context: Context) {
        // Resize the CEF browser view to fill the container.
        for subview in nsView.subviews {
            subview.frame = nsView.bounds
            subview.autoresizingMask = [.width, .height]
        }
    }
}
