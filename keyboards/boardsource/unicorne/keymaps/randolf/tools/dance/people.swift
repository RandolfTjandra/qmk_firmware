// Cuts the people out of every picture in a folder:  people <folder> <part> <parts>   writes 0000.mask.png next to 0000.jpg
import Vision; import CoreImage; import ImageIO; import Foundation
let a = CommandLine.arguments, dir = URL(fileURLWithPath: a[1]), part = Int(a[2])!, parts = Int(a[3])!, ctx = CIContext()
let all = try! FileManager.default.contentsOfDirectory(at: dir, includingPropertiesForKeys: nil).filter { $0.pathExtension == "jpg" }.sorted { $0.path < $1.path }
for (i, u) in all.enumerated() where i % parts == part {
  autoreleasepool {
    let im = CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithURL(u as CFURL, nil)!, 0, nil)!, h = VNImageRequestHandler(cgImage: im), q = VNGenerateForegroundInstanceMaskRequest()
    try! h.perform([q])
    guard let r = q.results?.first else { return }
    let b = try! r.generateScaledMaskForImage(forInstances: r.allInstances, from: h)
    try! ctx.writePNGRepresentation(of: CIImage(cvPixelBuffer: b), to: u.deletingPathExtension().appendingPathExtension("mask.png"), format: .L8, colorSpace: CGColorSpace(name: CGColorSpace.linearGray)!)
  }
}
