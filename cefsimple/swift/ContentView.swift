import SwiftUI

struct ContentView: View {
    var body: some View {
        VStack(spacing: 0) {
            // Native SwiftUI toolbar area
            HStack {
                Text("CEF + SwiftUI")
                    .font(.headline)
                    .padding(.leading, 12)
                Spacer()
            }
            .frame(height: 40)
            .background(.ultraThinMaterial)

            // CEF browser view fills the rest
            BrowserView()
        }
    }
}
