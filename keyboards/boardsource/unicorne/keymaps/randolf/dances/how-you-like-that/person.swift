// Tells the people in a picture apart:  person <folder> <part> <parts>   writes 0000.who.png next to 0000.jpg: 0 = nobody, 1, 2, 3, 4 = each person
import Vision; import CoreImage; import ImageIO; import Foundation; import UniformTypeIdentifiers
let a = CommandLine.arguments, dir = URL(fileURLWithPath: a[1]), part = Int(a[2])!, parts = Int(a[3])!
let all = try! FileManager.default.contentsOfDirectory(at: dir, includingPropertiesForKeys: nil).filter { $0.pathExtension == "jpg" }.sorted { $0.path < $1.path }
for (i, u) in all.enumerated() where i % parts == part {
  autoreleasepool {
    let im = CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithURL(u as CFURL, nil)!, 0, nil)!, h = VNImageRequestHandler(cgImage: im), q = VNGeneratePersonInstanceMaskRequest()
    try! h.perform([q])
    guard let r = q.results?.first else { return }
    let w = im.width, ht = im.height; var who = [UInt8](repeating: 0, count: w * ht), best = [Float](repeating: 0.5, count: w * ht)
    for n in r.allInstances {
      let b = try! r.generateScaledMaskForImage(forInstances: [n], from: h); CVPixelBufferLockBaseAddress(b, .readOnly)
      let p = CVPixelBufferGetBaseAddress(b)!, s = CVPixelBufferGetBytesPerRow(b)
      for y in 0..<ht { let row = (p + y * s).assumingMemoryBound(to: Float.self); for x in 0..<w where row[x] > best[y * w + x] { best[y * w + x] = row[x]; who[y * w + x] = UInt8(n) } }
      CVPixelBufferUnlockBaseAddress(b, .readOnly)
    }
    let c = CGImage(width: w, height: ht, bitsPerComponent: 8, bitsPerPixel: 8, bytesPerRow: w, space: CGColorSpaceCreateDeviceGray(), bitmapInfo: CGBitmapInfo(rawValue: 0), provider: CGDataProvider(data: Data(who) as CFData)!, decode: nil, shouldInterpolate: false, intent: .defaultIntent)!
    let d = CGImageDestinationCreateWithURL(u.deletingPathExtension().appendingPathExtension("who.png") as CFURL, UTType.png.identifier as CFString, 1, nil)!; CGImageDestinationAddImage(d, c, nil); CGImageDestinationFinalize(d)
  }
}
