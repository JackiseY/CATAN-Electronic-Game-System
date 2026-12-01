import SwiftUI

enum CatanTheme {
    static let red = Color(red: 0.68, green: 0.07, blue: 0.10)
    static let gold = Color(red: 1.0, green: 0.78, blue: 0.20)
    static let ink = Color(red: 0.20, green: 0.12, blue: 0.08)
    static let canvas = Color(uiColor: UIColor { $0.userInterfaceStyle == .dark
        ? UIColor(red: 0.12, green: 0.09, blue: 0.08, alpha: 1)
        : UIColor(red: 1.0, green: 0.97, blue: 0.90, alpha: 1) })
    static let accent = Color(uiColor: UIColor { $0.userInterfaceStyle == .dark
        ? UIColor(red: 1.0, green: 0.79, blue: 0.29, alpha: 1)
        : UIColor(red: 0.68, green: 0.07, blue: 0.10, alpha: 1) })
}

struct CatanHero: View {
    let title: String
    let subtitle: String
    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            HStack(spacing: 14) {
                Image("CatanLogo").resizable().scaledToFit().frame(width: 76, height: 76)
                    .clipShape(RoundedRectangle(cornerRadius: 18)).accessibilityHidden(true)
                VStack(alignment: .leading, spacing: 3) {
                    Text("CATAN").font(.system(.largeTitle, design: .serif, weight: .bold)).foregroundStyle(CatanTheme.gold)
                    Text("BOARD COMPANION").font(.caption.weight(.semibold)).tracking(1.8).foregroundStyle(.white)
                }
                Spacer(minLength: 0)
            }
            Text(title).font(.title2.bold()).foregroundStyle(.white)
            Text(subtitle).font(.subheadline).foregroundStyle(.white.opacity(0.92)).fixedSize(horizontal: false, vertical: true)
        }.frame(maxWidth: .infinity, alignment: .leading).padding(22)
            .background(LinearGradient(colors: [CatanTheme.red, Color(red: 0.43, green: 0.03, blue: 0.07)], startPoint: .topLeading, endPoint: .bottomTrailing))
            .clipShape(RoundedRectangle(cornerRadius: 24))
    }
}

struct CatanCard: ViewModifier {
    func body(content: Content) -> some View {
        content.padding(18).frame(maxWidth: .infinity, alignment: .leading)
            .background(.background).clipShape(RoundedRectangle(cornerRadius: 20))
            .overlay(RoundedRectangle(cornerRadius: 20).stroke(CatanTheme.gold.opacity(0.55), lineWidth: 1))
    }
}
extension View { func catanCard() -> some View { modifier(CatanCard()) } }
