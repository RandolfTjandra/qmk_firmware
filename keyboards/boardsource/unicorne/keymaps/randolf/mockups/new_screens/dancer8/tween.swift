// tween <folder>: makes in-between frames. Reads jobs "a b t out [flow]" on stdin (flow: don't swing her limbs); frames are <a>.m.png (her mask),
// <a>.r.png (light and dark) and <a>.j (her joints). Follows her movement with macOS Vision's optical flow, from both sides, and writes <out>.m.png and
// <out>.r.png plus a line "out agreement": how well the two sides agree about where she is (1 = perfectly).
import Vision; import CoreImage; import ImageIO; import Foundation
let dir=URL(fileURLWithPath:CommandLine.arguments[1])
struct Pic { var w:Int, h:Int, p:[UInt8] }
func cg(_ n:String)->CGImage { CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithURL(dir.appendingPathComponent(n) as CFURL,nil)!,0,nil)! }
func grey(_ im:CGImage)->Pic { var p=[UInt8](repeating:0,count:im.width*im.height); p.withUnsafeMutableBytes{ let c=CGContext(data:$0.baseAddress,width:im.width,height:im.height,bitsPerComponent:8,bytesPerRow:im.width,space:CGColorSpaceCreateDeviceGray(),bitmapInfo:0)!; c.draw(im,in:CGRect(x:0,y:0,width:im.width,height:im.height)) }; return Pic(w:im.width,h:im.height,p:p) }
func save(_ a:Pic,_ n:String){ var p=a.p; let im=p.withUnsafeMutableBytes{ CGContext(data:$0.baseAddress,width:a.w,height:a.h,bitsPerComponent:8,bytesPerRow:a.w,space:CGColorSpaceCreateDeviceGray(),bitmapInfo:0)!.makeImage()! }
  let d=CGImageDestinationCreateWithURL(dir.appendingPathComponent(n) as CFURL,"public.png" as CFString,1,nil)!; CGImageDestinationAddImage(d,im,nil); CGImageDestinationFinalize(d) }
func flow(_ a:CGImage,_ b:CGImage)->[SIMD2<Float>] { // where each pixel of a goes in b
  let r=VNGenerateOpticalFlowRequest(targetedCGImage:b); r.computationAccuracy = .veryHigh; r.outputPixelFormat=kCVPixelFormatType_TwoComponent32Float
  try! VNImageRequestHandler(cgImage:a).perform([r]); let q=r.results!.first!.pixelBuffer; CVPixelBufferLockBaseAddress(q,.readOnly); defer{CVPixelBufferUnlockBaseAddress(q,.readOnly)}
  let W=CVPixelBufferGetWidth(q),H=CVPixelBufferGetHeight(q),s=CVPixelBufferGetBytesPerRow(q)/8,p=CVPixelBufferGetBaseAddress(q)!.assumingMemoryBound(to:SIMD2<Float>.self)
  var o=[SIMD2<Float>](repeating:.zero,count:a.width*a.height); let kx=Float(W)/Float(a.width),ky=Float(H)/Float(a.height)
  for y in 0..<a.height { for x in 0..<a.width { let v=p[min(H-1,Int(Float(y)*ky))*s+min(W-1,Int(Float(x)*kx))]; o[y*a.width+x]=SIMD2(v.x/kx,v.y/ky) } }; return o }
typealias P2=SIMD2<Float>
struct Bone { var a0:P2,a1:P2,b0:P2,b1:P2; var ext:Float }
func joints(_ n:String)->[String:P2] { var o:[String:P2]=[:]; for l in ((try? String(contentsOf:dir.appendingPathComponent(n+".j"),encoding:.utf8)) ?? "").split(separator:"\n") { let q=l.split(separator:" "); o[String(q[0])]=P2(Float(q[1])!,Float(q[2])!) }; return o }
// her limbs at time t between two frames: each swings on its joint, along an arc
func bones(_ A:[String:P2],_ B:[String:P2],_ t:Float)->[Bone] { var at:[String:P2]=[:], o:[Bone]=[]
  func mix(_ k:String)->P2? { if let c=at[k] {return c}; guard let a=A[k],let b=B[k] else {return nil}; at[k]=a+(b-a)*t; return at[k] }
  func swing(_ p:String,_ c:String) { guard let a0=A[p],let a1=A[c],let b0=B[p],let b1=B[c],let q=mix(p) else {return}; let u=a1-a0,v=b1-b0,la=(u*u).sum().squareRoot(),lb=(v*v).sum().squareRoot(),aa=atan2(u.y,u.x); var d=atan2(v.y,v.x)-aa; while d > .pi {d-=2 * .pi}; while d < -.pi {d+=2 * .pi}
    let l=la+(lb-la)*t,g=aa+d*t; at[c]=q+P2(cos(g),sin(g))*l }
  func add(_ p:String,_ c:String,_ e:Float) { if let a0=A[p],let a1=A[c],B[p] != nil,B[c] != nil,let b0=mix(p),let b1=mix(c) { o.append(Bone(a0:a0,a1:a1,b0:b0,b1:b1,ext:e)) } }
  for e in ["l","r"] { swing(e+"S",e+"E"); swing(e+"E",e+"W"); swing(e+"H",e+"K"); swing(e+"K",e+"A") }
  add("root","neck",0); add("neck","head",0.5); add("rS","lS",0); add("rH","lH",0)
  for e in ["l","r"] { add(e+"S",e+"E",0); add(e+"E",e+"W",0.6); add(e+"H",e+"K",0); add(e+"K",e+"A",0.25) }
  return o }
func carry(_ p:P2,_ b:Bone)->P2 { let u=b.a1-b.a0,v=b.b1-b.b0,la=max(1,(u*u).sum().squareRoot()),lb=max(1,(v*v).sum().squareRoot()),d=p-b.a0,s=(d*u).sum()/la,q=(d.y*u.x-d.x*u.y)/la,k=lb/la
  let S=s<0 ? s : s>la ? lb+s-la : s*k; return b.b0+v/lb*S+P2(-v.y,v.x)/lb*q }
func far(_ p:P2,_ b:Bone)->Float { let u=b.a1-b.a0,l=max(1,(u*u).sum()),s=min(1+b.ext,max(0,((p-b.a0)*u).sum()/l)),d=p-b.a0-u*s; return (d*d).sum() }
// where every pixel of her goes: a list of (from pixel, to place); her body also stays behind an arm that crosses it
func paths(_ m:Pic,_ bs:[Bone])->[(Int,P2)] { var o:[(Int,P2)]=[]; o.reserveCapacity(m.w*m.h/3); let torso=bs.first
  let r=torso.map{ (b:Bone)->Float in let u=b.a1-b.a0; return (u*u).sum()*0.05 } ?? 0
  for y in 0..<m.h { for x in 0..<m.w { let i=y*m.w+x; if m.p[i]<128 {continue}; let p=P2(Float(x),Float(y)); if bs.isEmpty { o.append((i,p)); continue }
    var W:Float=0, S=P2.zero; for b in bs { let d=far(p,b)+4, w=1/(d*d*d); W+=w; S+=w*carry(p,b) }; let q=S/W; o.append((i,q))
    if let c=torso, far(p,c)<r { let z=carry(p,c); if ((z-q)*(z-q)).sum()>4 { o.append((i,z)) } } } }
  return o }
func splat(_ m:Pic,_ c:Pic,_ f:[(Int,P2)])->([Float],[Float]) { // carry her pixels along their paths
  var w=[Float](repeating:0,count:m.w*m.h), v=w
  for (i,p) in f { let x0=Int(p.x.rounded(.down)), y0=Int(p.y.rounded(.down)), u=p.x-Float(x0), q=p.y-Float(y0)
    for (dx,dy,k) in [(0,0,(1-u)*(1-q)),(1,0,u*(1-q)),(0,1,(1-u)*q),(1,1,u*q)] where x0+dx>=0&&x0+dx<m.w&&y0+dy>=0&&y0+dy<m.h { let j=(y0+dy)*m.w+x0+dx; w[j]+=k; v[j]+=k*Float(c.p[i]) } }
  // close the small gaps that open where she stretches
  var a=w, b=v
  for y in 0..<m.h { for x in 0..<m.w { let i=y*m.w+x; if w[i]>0.4 { a[i]=1; b[i]=v[i]/w[i]; continue }; var s:Float=0, z:Float=0; for dy in -2...2 { for dx in -2...2 { let X=x+dx,Y=y+dy; if X>=0&&X<m.w&&Y>=0&&Y<m.h { s+=min(1,w[Y*m.w+X]); z+=w[Y*m.w+X]>0 ? v[Y*m.w+X]/w[Y*m.w+X]*min(1,w[Y*m.w+X]) : 0 } } }; a[i]=s>14 ? 1 : 0; b[i]=s>0 ? z/s : 0 } }
  return (a,b) }
func iou(_ a:[Float],_ b:[Float])->Float { var i:Float=0,u:Float=0; for k in 0..<a.count { let x=a[k]>0.5,y=b[k]>0.5; if x&&y {i+=1}; if x||y {u+=1} }; return u>0 ? i/u : 1 }
func image(_ m:[Float],_ v:[Float],_ w:Int,_ h:Int)->CGImage { var p=[UInt8](repeating:90,count:w*h); for i in 0..<p.count where m[i]>0.5 { p[i]=UInt8(max(0,min(255,v[i]))) }; return p.withUnsafeMutableBytes{ CGContext(data:$0.baseAddress,width:w,height:h,bitsPerComponent:8,bytesPerRow:w,space:CGColorSpaceCreateDeviceGray(),bitmapInfo:0)!.makeImage()! } }
func plain(_ m:Pic,_ c:Pic)->CGImage { image(m.p.map{Float($0)/255},c.p.map{Float($0)},m.w,m.h) }
// one side's plan: swing the limbs, then follow what's left of the movement; or movement alone when that lands her closer
struct Plan { var ja:[String:P2], jb:[String:P2], limbs:Bool, rest:[P2], score:Float }
func plan(_ ma:Pic,_ ca:Pic,_ mb:Pic,_ cb:Pic,_ ja:[String:P2],_ jb:[String:P2])->Plan { let goal=mb.p.map{Float($0)/255}, B=plain(mb,cb); var best:Plan?
  for limbs in [false,true] { let bs=limbs ? bones(ja,jb,1) : []; if limbs && bs.count<4 {continue}; let (w,v)=splat(ma,ca,paths(ma,bs)), f=flow(image(w,v,ma.w,ma.h),B); var q=Plan(ja:ja,jb:jb,limbs:limbs,rest:f,score:0); q.score=iou(move(ma,ca,q,1).0,goal); if best==nil || q.score>best!.score {best=q} }
  return best! }
func move(_ m:Pic,_ c:Pic,_ q:Plan,_ t:Float)->([Float],[Float]) { let end=paths(m,q.limbs ? bones(q.ja,q.jb,1) : []), now=t==1 ? end : paths(m,q.limbs ? bones(q.ja,q.jb,t) : []); var o:[(Int,P2)]=[]; o.reserveCapacity(now.count)
  var E:[Int:P2]=[:]; if t != 1 { for (i,p) in end where E[i]==nil {E[i]=p} }
  for (i,p) in now { let e=t==1 ? p : E[i]!, x=min(m.w-1,max(0,Int(e.x))), y=min(m.h-1,max(0,Int(e.y))); o.append((i,p+q.rest[y*m.w+x]*t)) }
  return splat(m,c,o) }
var cache:[String:(Plan,Plan)]=[:]
while let l=readLine() { let j=l.split(separator:" ").map(String.init); if j.count<4 {continue}; let t=Float(j[2])!, ma=grey(cg(j[0]+".m.png")), mb=grey(cg(j[1]+".m.png")), ca=grey(cg(j[0]+".r.png")), cb=grey(cg(j[1]+".r.png")), key=j[0]+"-"+j[1]
  let still=j.count>4, ja=still ? [:] : joints(j[0]), jb=still ? [:] : joints(j[1]), (F,G)=cache[key] ?? (plan(ma,ca,mb,cb,ja,jb),plan(mb,cb,ma,ca,jb,ja)); cache=[key:(F,G)]
  let useA=abs(t-0.5)<0.12 ? F.score>=G.score : t<0.5, (a,va)=useA ? move(ma,ca,F,t) : move(mb,cb,G,1-t); var m=Pic(w:ma.w,h:ma.h,p:ma.p), c=m // one side only, so she never thickens
  for i in 0..<a.count { m.p[i]=a[i]>0.5 ? 255 : 0; c.p[i]=UInt8(max(0,min(255,va[i]))) }
  let A=ma.p.map{Float($0)/255}, B=mb.p.map{Float($0)/255}; save(m,j[3]+".m.png"); save(c,j[3]+".r.png"); print(j[3],useA ? F.score : G.score,iou(A,B),iou(A,a),iou(a,B),(useA ? F : G).limbs ? "limbs" : "flow") }
