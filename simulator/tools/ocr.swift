// Text boxes in a picture, with macOS's own text recognition (Vision): one line of JSON per text
// line found, {"text", "conf", "box": [x0, y0, x1, y1]} in image pixels, top left at 0,0.
// comic.js --pages runs it to tell the speech from the drawing.
//
//   swift simulator/tools/ocr.swift <image>
import Foundation
import Vision
import AppKit

guard CommandLine.arguments.count > 1,
      let img = NSImage(contentsOfFile: CommandLine.arguments[1]),
      let cg = img.cgImage(forProposedRect: nil, context: nil, hints: nil) else {
  FileHandle.standardError.write("usage: swift ocr.swift <image>\n".data(using: .utf8)!)
  exit(1)
}
let w = Double(cg.width), h = Double(cg.height)
let req = VNRecognizeTextRequest()
req.recognitionLevel = .accurate
req.usesLanguageCorrection = true
req.automaticallyDetectsLanguage = false   // English only: no Cyrillic look-alikes (14тн for 14TH)
req.recognitionLanguages = ["en-US"]
try VNImageRequestHandler(cgImage: cg, options: [:]).perform([req])
for o in req.results ?? [] {
  guard let c = o.topCandidates(1).first else { continue }
  let b = o.boundingBox   // normalised, origin bottom left
  let box = [b.minX * w, (1 - b.maxY) * h, b.maxX * w, (1 - b.minY) * h].map { ($0 * 10).rounded() / 10 }
  let line: [String: Any] = ["text": c.string, "conf": c.confidence, "box": box]
  let data = try JSONSerialization.data(withJSONObject: line)
  print(String(data: data, encoding: .utf8)!)
}
