import SwiftUI

struct MllmView: View {
    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(alignment: .leading, spacing: 20) {
                    CatanHero(title: "Choose your model provider", subtitle: "Recognize a board with AI, then review every hex before export.")
                    NavigationLink { ContentView(gemini: true) } label: {
                        provider("Gemini", company: "Google", detail: "Choose a model and use your own API key", symbol: "sparkles", available: true)
                    }.buttonStyle(.plain).accessibilityIdentifier("providerGemini")
                    NavigationLink { ProviderPlaceholder(name: "ChatGPT", company: "OpenAI") } label: {
                        provider("ChatGPT", company: "OpenAI", detail: "Integration planned", symbol: "bubble.left.and.bubble.right", available: false)
                    }.buttonStyle(.plain).accessibilityIdentifier("providerChatGPT")
                    NavigationLink { ProviderPlaceholder(name: "Claude", company: "Anthropic") } label: {
                        provider("Claude", company: "Anthropic", detail: "Integration planned", symbol: "sun.max", available: false)
                    }.buttonStyle(.plain).accessibilityIdentifier("providerClaude")
                    Label("Cloud recognition sends your selected photo to the provider only when you tap Send.", systemImage: "network").font(.footnote).foregroundStyle(.secondary)
                }.padding(20).padding(.bottom, 70)
            }.background(CatanTheme.canvas).navigationTitle("MLLM")
        }
    }
    private func provider(_ name: String, company: String, detail: String, symbol: String, available: Bool) -> some View {
        HStack(spacing: 16) {
            Group {
                if name == "ChatGPT" || name == "Claude" {
                    Image(name == "ChatGPT" ? "OpenAILogo" : "ClaudeLogo").resizable().scaledToFit().padding(name == "ChatGPT" ? 0 : 8)
                } else {
                    Image(systemName: symbol).font(.title2).foregroundStyle(CatanTheme.accent)
                }
            }.frame(width: 48, height: 48).background(CatanTheme.gold.opacity(0.2)).clipShape(RoundedRectangle(cornerRadius: 12)).accessibilityHidden(true)
            VStack(alignment: .leading, spacing: 5) {
                Text(name).font(.title3.bold())
                Text(company).font(.subheadline)
                Text(detail).font(.caption).foregroundStyle(.secondary)
            }
            Spacer()
            Image(systemName: available ? "chevron.right" : "clock").accessibilityHidden(true)
        }.foregroundStyle(.primary).multilineTextAlignment(.leading).catanCard()
    }
}

struct ProviderPlaceholder: View {
    let name: String
    let company: String
    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 20) {
                Image(systemName: "clock").font(.largeTitle)
                Text("\(name) is coming later").font(.title2.bold())
                Text("The \(company) connection is not available yet. Model selection and API settings will appear here when this integration is ready.")
                Text("No photo is uploaded and no API request is made from this screen.").font(.subheadline).foregroundStyle(.secondary)
                Button("Model selection unavailable") {}.buttonStyle(.bordered).disabled(true)
            }.padding(24)
        }.background(CatanTheme.canvas).navigationTitle(name).navigationBarTitleDisplayMode(.inline)
    }
}
