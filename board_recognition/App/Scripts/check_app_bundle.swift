import Foundation

// CFBundle must recognize the app before Simulator installation can succeed.
let arguments = CommandLine.arguments
if arguments.count != 2 { fatalError("Usage: swift check_app_bundle.swift PATH_TO_APP") }
let url = URL(fileURLWithPath: arguments[1])
guard let bundle = Bundle(url: url), let identifier = bundle.bundleIdentifier, !identifier.isEmpty,
      let resources = bundle.resourceURL?.appendingPathComponent("AppResources") else {
    fatalError("The app bundle is not recognized or has no bundle identifier.")
}
let required = ["sample_board.jpeg", "reference_board.jpeg", "terrain_profiles.json", "Templates/manifest.json", "GeminiConfig.example.json"]
for file in required {
    guard FileManager.default.fileExists(atPath: resources.appendingPathComponent(file).path) else { fatalError("Missing packaged resource: \(file)") }
}
let manifest = try JSONSerialization.jsonObject(with: Data(contentsOf: resources.appendingPathComponent("Templates/manifest.json"))) as! [[String: Any]]
for entry in manifest {
    guard let name = entry["file"] as? String,
          FileManager.default.fileExists(atPath: resources.appendingPathComponent("Templates/" + name).path) else { fatalError("Missing digit template") }
}
print("Bundle recognized: \(identifier); required app resources and \(manifest.count) templates are present.")

// Inspect paths only: never print credential values from an older developer build.
let entries = FileManager.default.enumerator(at: url, includingPropertiesForKeys: nil)!
for case let file as URL in entries {
    let name = file.lastPathComponent.lowercased()
    if name.hasSuffix(".local.json") || name.hasPrefix(".env") || name.hasSuffix(".p12") || name.hasSuffix(".p8") {
        fatalError("Private configuration was packaged. Rebuild into a clean DerivedData directory.")
    }
}
print("No private config or environment files were packaged.")
