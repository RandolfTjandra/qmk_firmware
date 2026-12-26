// Finds everybody's joints in every picture of a folder:  poses <folder> <part> <parts>   prints: picture x y confidence (x 19 joints, in pixels), one line a person
import Vision; import ImageIO; import Foundation
let a = CommandLine.arguments, dir = URL(fileURLWithPath: a[1]), part = Int(a[2])!, parts = Int(a[3])!
let J: [VNHumanBodyPoseObservation.JointName] = [.nose, .leftEye, .rightEye, .leftEar, .rightEar, .neck, .leftShoulder, .rightShoulder, .leftElbow, .rightElbow, .leftWrist, .rightWrist, .root, .leftHip, .rightHip, .leftKnee, .rightKnee, .leftAnkle, .rightAnkle]
let all = try! FileManager.default.contentsOfDirectory(at: dir, includingPropertiesForKeys: nil).filter { $0.pathExtension == "jpg" }.sorted { $0.path < $1.path }
for (i, u) in all.enumerated() where i % parts == part {
  autoreleasepool {
    let im = CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithURL(u as CFURL, nil)!, 0, nil)!, q = VNDetectHumanBodyPoseRequest(), w = Double(im.width), h = Double(im.height)
    try! VNImageRequestHandler(cgImage: im).perform([q])
    for o in q.results ?? [] {
      guard let p = try? o.recognizedPoints(.all) else { continue }
      print(u.deletingPathExtension().lastPathComponent, J.map { j in p[j].map { String(format: "%.0f %.0f %.2f", $0.location.x * w, (1 - $0.location.y) * h, $0.confidence) } ?? "0 0 0" }.joined(separator: " "))
    }
  }
}
