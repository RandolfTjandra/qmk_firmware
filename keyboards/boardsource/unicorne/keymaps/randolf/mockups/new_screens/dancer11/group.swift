// Trace all dancers in the central studio area.
import Vision; import CoreImage; import ImageIO; import Foundation
let dir=URL(fileURLWithPath:CommandLine.arguments[1]), ctx=CIContext()
for u in try! FileManager.default.contentsOfDirectory(at:dir,includingPropertiesForKeys:nil).sorted(by:{$0.path<$1.path}) where u.pathExtension=="jpg" && !u.path.contains(".mask.") {
  let im=CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithURL(u as CFURL,nil)!,0,nil)!.cropping(to:CGRect(x:100,y:100,width:760,height:400))!, h=VNImageRequestHandler(cgImage:im), q=VNGenerateForegroundInstanceMaskRequest()
  try! h.perform([q]); guard let r=q.results?.first else { print("nobody found in",u.lastPathComponent); continue }
  let all=r.allInstances
  let b=try! r.generateScaledMaskForImage(forInstances:all,from:h)
  try! ctx.writePNGRepresentation(of:CIImage(cvPixelBuffer:b),to:u.deletingPathExtension().appendingPathExtension("mask.png"),format:.L8,colorSpace:CGColorSpace(name:CGColorSpace.linearGray)!)
}
