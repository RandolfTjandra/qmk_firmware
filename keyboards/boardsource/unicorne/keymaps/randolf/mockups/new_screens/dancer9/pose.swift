import Vision; import ImageIO; import Foundation; import simd
// pose <folder>: 3D and 2D body joints + hands for every NNNN.png -> pose.json
let dir=URL(fileURLWithPath:CommandLine.arguments[1]); var out:[[String:Any]]=[]
for u in try! FileManager.default.contentsOfDirectory(at:dir,includingPropertiesForKeys:nil).sorted(by:{$0.path<$1.path}) where u.pathExtension=="png" && u.lastPathComponent.count==8 {
  let im=CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithURL(u as CFURL,nil)!,0,nil)!, h=VNImageRequestHandler(cgImage:im), W=Double(im.width), H=Double(im.height)
  let a=VNDetectHumanBodyPose3DRequest(), b=VNDetectHumanBodyPoseRequest(), c=VNDetectHumanHandPoseRequest(); c.maximumHandCount=6
  try? h.perform([a]); try? h.perform([b]); try? h.perform([c]); var f:[String:Any]=["w":W,"h":H]
  if let r=a.results?.first { var j:[String:[Double]]=[:]
    for n in r.availableJointNames { if let p=try? r.recognizedPoint(n) { let m=p.position.columns.3; let q=try? r.pointInImage(n); j[n.rawValue.rawValue]=[Double(m.x),Double(m.y),Double(m.z),(q?.x ?? 0)*W,(1-(q?.y ?? 0))*H] } }
    f["d3"]=j }
  f["d2"]=(b.results ?? []).map{ r in var j:[String:[Double]]=[:]; for (n,p) in (try? r.recognizedPoints(.all)) ?? [:] { j[n.rawValue.rawValue]=[p.location.x*W,(1-p.location.y)*H,Double(p.confidence)] }; return j }
  f["hands"]=(c.results ?? []).map{ r in var j:[String:[Double]]=[:]; for (n,p) in (try? r.recognizedPoints(.all)) ?? [:] { j[n.rawValue.rawValue]=[p.location.x*W,(1-p.location.y)*H,Double(p.confidence)] }; return j }
  out.append(f) }
try! JSONSerialization.data(withJSONObject:out).write(to:dir.appendingPathComponent("pose.json"))
print(dir.lastPathComponent,out.count,"frames; 3D in",out.filter{$0["d3"] != nil}.count,"; people",out.map{($0["d2"] as! [Any]).count},"; hands",out.map{($0["hands"] as! [Any]).count})
