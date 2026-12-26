// cutout <folder>: for each NNNN.png in it, writes NNNN.mask.png with the person white. macOS Vision, all on this machine.
import Vision; import CoreImage; import ImageIO; import Foundation
let dir=URL(fileURLWithPath:CommandLine.arguments[1]), ctx=CIContext()
for u in try! FileManager.default.contentsOfDirectory(at:dir,includingPropertiesForKeys:nil).sorted(by:{$0.path<$1.path}) where u.pathExtension=="png" && !u.path.contains(".mask.") {
  let im=CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithURL(u as CFURL,nil)!,0,nil)!, h=VNImageRequestHandler(cgImage:im), q=VNGenerateForegroundInstanceMaskRequest()
  try! h.perform([q]); guard let r=q.results?.first else { print("nobody found in",u.lastPathComponent); continue }
  // other dancers can be in shot: keep the one who's biggest and nearest the middle
  func score(_ k:Int)->Double { let b=try! r.generateScaledMaskForImage(forInstances:IndexSet(integer:k),from:h); CVPixelBufferLockBaseAddress(b,.readOnly); defer{CVPixelBufferUnlockBaseAddress(b,.readOnly)}
    let w=CVPixelBufferGetWidth(b), n=CVPixelBufferGetHeight(b), s=CVPixelBufferGetBytesPerRow(b)/4, p=CVPixelBufferGetBaseAddress(b)!.assumingMemoryBound(to:Float.self); var a=0.0, x=0.0
    for j in stride(from:0,to:n,by:4) { for i in stride(from:0,to:w,by:4) where p[j*s+i]>0.5 { a+=1; x+=Double(i) } }
    return a==0 ? 0 : a*(1-abs(x/a/Double(w)-0.5)*1.6) }
  let all=Array(r.allInstances), best=all.count==1 ? all[0] : all.max(by:{score($0)<score($1)})!
  let b=try! r.generateScaledMaskForImage(forInstances:IndexSet(integer:best),from:h)
  try! ctx.writePNGRepresentation(of:CIImage(cvPixelBuffer:b),to:u.deletingPathExtension().appendingPathExtension("mask.png"),format:.L8,colorSpace:CGColorSpace(name:CGColorSpace.linearGray)!)
}
