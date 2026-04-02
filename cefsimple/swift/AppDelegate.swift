import Cocoa
import SwiftUI

class AppDelegate: NSObject, NSApplicationDelegate {
    var window: NSWindow?
    var messageLoopTimer: Timer?

    func applicationDidFinishLaunching(_ notification: Notification) {
        // Build the menu bar with Cmd+Q.
        let mainMenu = NSMenu()
        let appMenuItem = NSMenuItem()
        mainMenu.addItem(appMenuItem)

        let appMenu = NSMenu(title: "cefsimple")
        appMenu.addItem(
            NSMenuItem(title: "Quit cefsimple",
                       action: #selector(NSApplication.terminate(_:)),
                       keyEquivalent: "q"))
        appMenuItem.submenu = appMenu
        NSApp.mainMenu = mainMenu

        // Create the main window with SwiftUI content.
        let contentView = ContentView()
        let hostingView = NSHostingView(rootView: contentView)

        window = NSWindow(
            contentRect: NSRect(x: 0, y: 0, width: 1024, height: 768),
            styleMask: [.titled, .closable, .resizable, .miniaturizable],
            backing: .buffered,
            defer: false)
        window?.title = "CEF + SwiftUI"
        window?.contentView = hostingView
        window?.center()
        window?.makeKeyAndOrderFront(nil)

        // Start the CEF message loop timer (~60fps).
        messageLoopTimer = Timer.scheduledTimer(withTimeInterval: 1.0 / 60.0,
                                                repeats: true) { _ in
            CEFBridge.doMessageLoopWork()
        }
    }

    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool {
        return true
    }

    func applicationShouldTerminate(_ sender: NSApplication) -> NSApplication.TerminateReply {
        CEFBridge.closeAllBrowsers()
        // Give CEF a moment to close, then shut down.
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.1) {
            CEFBridge.shutdown()
            NSApp.reply(toApplicationShouldTerminate: true)
        }
        return .terminateLater
    }
}
