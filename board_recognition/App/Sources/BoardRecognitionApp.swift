import SwiftUI

@main
struct BoardRecognitionApp: App {
    var body: some Scene {
        WindowGroup {
            TabView {
                NavigationStack { ContentView() }.tabItem { Label("Traditional CV", systemImage: "hexagon") }
                MllmView().tabItem { Label("MLLM", systemImage: "sparkles") }
            }.tint(CatanTheme.accent)
        }
    }
}
