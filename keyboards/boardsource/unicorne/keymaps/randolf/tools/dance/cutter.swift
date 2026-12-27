// Cuts people out, or finds their joints, for picture after picture, without any files.
// In (stdin):  int32 kind, width, height; then width x height x 4 bytes, BGRA.   kind 1 = everybody's mask, 2 = joints
// Out (stdout): kind 1: int32 count; if not 0, width x height bytes, 0 to 255.   kind 2: int32 people; for each 19 x (x, y, how sure) as float32, in pixels
import Vision; import CoreVideo; import Foundation
let J: [VNHumanBodyPoseObservation.JointName] = [.nose, .leftEye, .rightEye, .leftEar, .rightEar, .neck, .leftShoulder, .rightShoulder, .leftElbow, .rightElbow, .leftWrist, .rightWrist, .root, .leftHip, .rightHip, .leftKnee, .rightKnee, .leftAnkle, .rightAnkle]
func fill(_ p: UnsafeMutableRawPointer, _ n: Int) -> Bool { fread(p, 1, n, stdin) == n }
func put(_ p: UnsafeRawPointer, _ n: Int) { fwrite(p, 1, n, stdout) }
func count(_ n: Int) { var v = Int32(n); put(&v, 4) }
var head = [Int32](repeating: 0, count: 3)
while head.withUnsafeMutableBytes({ fill($0.baseAddress!, 12) }) {
  autoreleasepool {
    let w = Int(head[1]), h = Int(head[2]); var made: CVPixelBuffer?
    CVPixelBufferCreate(nil, w, h, kCVPixelFormatType_32BGRA, [kCVPixelBufferIOSurfacePropertiesKey: [:]] as CFDictionary, &made)
    let b = made!; CVPixelBufferLockBaseAddress(b, []); let base = CVPixelBufferGetBaseAddress(b)!, step = CVPixelBufferGetBytesPerRow(b)
    for r in 0..<h { if !fill(base + r * step, w * 4) { exit(1) } }
    CVPixelBufferUnlockBaseAddress(b, []); let v = VNImageRequestHandler(cvPixelBuffer: b)
    if head[0] == 2 {
      let q = VNDetectHumanBodyPoseRequest(); try? v.perform([q]); let all = (q.results ?? []).compactMap { try? $0.recognizedPoints(.all) }; count(all.count)
      for p in all {
        var f = [Float](); for j in J { if let q = p[j] { f += [Float(q.location.x) * Float(w), Float(1 - q.location.y) * Float(h), q.confidence] } else { f += [0, 0, 0] } }
        f.withUnsafeBytes { put($0.baseAddress!, $0.count) }
      }
    } else {
      let q = VNGenerateForegroundInstanceMaskRequest(); try? v.perform([q])
      guard let r = q.results?.first, let m = try? r.generateScaledMaskForImage(forInstances: r.allInstances, from: v) else { count(0); fflush(stdout); return }
      count(r.allInstances.count); CVPixelBufferLockBaseAddress(m, .readOnly)
      let mb = CVPixelBufferGetBaseAddress(m)!, ms = CVPixelBufferGetBytesPerRow(m); var row = [UInt8](repeating: 0, count: w)
      for y in 0..<h { let s = (mb + y * ms).assumingMemoryBound(to: Float.self); for x in 0..<w { row[x] = UInt8(max(0, min(1, s[x])) * 255 + 0.5) }; put(row, w) }
      CVPixelBufferUnlockBaseAddress(m, .readOnly)
    }
    fflush(stdout)
  }
}
