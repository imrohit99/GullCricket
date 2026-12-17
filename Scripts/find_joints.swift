// Finds the body in each picture with Apple Vision, prints its joints in pixels and metres, and saves a copy with them drawn on.
// Build and run on a Mac: swiftc -O -o /tmp/find_joints Scripts/find_joints.swift && /tmp/find_joints <output folder> <pictures...>
import AppKit
import Vision
import simd

let args = CommandLine.arguments
let out = args[1]
let bones: [(VNHumanBodyPoseObservation.JointName, VNHumanBodyPoseObservation.JointName)] = [
    (.leftShoulder, .rightShoulder), (.leftShoulder, .leftElbow), (.leftElbow, .leftWrist), (.rightShoulder, .rightElbow), (.rightElbow, .rightWrist),
    (.leftShoulder, .leftHip), (.rightShoulder, .rightHip), (.leftHip, .rightHip), (.leftHip, .leftKnee), (.leftKnee, .leftAnkle), (.rightHip, .rightKnee), (.rightKnee, .rightAnkle), (.neck, .nose)]
for path in args[2...] {
    guard let src = CGImageSourceCreateWithURL(URL(fileURLWithPath: path) as CFURL, nil), let image = CGImageSourceCreateImageAtIndex(src, 0, nil) else { print("cannot read", path); continue }
    let name = URL(fileURLWithPath: path).deletingPathExtension().lastPathComponent
    let two = VNDetectHumanBodyPoseRequest(), three = VNDetectHumanBodyPose3DRequest()
    let start = Date()
    do { try VNImageRequestHandler(cgImage: image).perform([two, three]) } catch { print(name, "failed:", error); continue }
    print(name, "people 2D:", two.results?.count ?? 0, "3D:", three.results?.count ?? 0, String(format: "%.2f s", Date().timeIntervalSince(start)))
    if let body = three.results?.first {
        print("  height \(body.bodyHeight) m")
        for joint in body.availableJointNames {
            if let p = try? body.recognizedPoint(joint) { let t = p.position.columns.3; print(String(format: "  %@ %.2f %.2f %.2f", joint.rawValue.rawValue, t.x, t.y, t.z)) }
        }
    }
    let w = image.width, h = image.height
    func span(_ o: VNHumanBodyPoseObservation) -> Double {
        let ys = ((try? o.recognizedPoints(.all)) ?? [:]).values.filter { $0.confidence > 0.1 }.map { $0.y }
        return (ys.max() ?? 0) - (ys.min() ?? 0)
    }
    if let who = (two.results ?? []).max(by: { span($0) < span($1) }), let all = try? who.recognizedPoints(.all) {
        for (k, p) in all.sorted(by: { $0.key.rawValue.rawValue < $1.key.rawValue.rawValue }) where p.confidence > 0.05 {
            print("  2D", k.rawValue.rawValue, Int(p.x * Double(w)), Int((1 - p.y) * Double(h)), String(format: "%.2f", p.confidence))
        }
    }
    let g = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.noneSkipFirst.rawValue)!
    g.draw(image, in: CGRect(x: 0, y: 0, width: w, height: h))
    for person in two.results ?? [] {
        for (a, b) in bones {
            guard let p = try? person.recognizedPoint(a), let q = try? person.recognizedPoint(b), p.confidence > 0.1, q.confidence > 0.1 else { continue }
            g.setStrokeColor(CGColor(red: 1, green: 0.2, blue: 0.1, alpha: 1)); g.setLineWidth(CGFloat(w) / 120)
            g.move(to: CGPoint(x: p.x * Double(w), y: p.y * Double(h))); g.addLine(to: CGPoint(x: q.x * Double(w), y: q.y * Double(h))); g.strokePath()
        }
    }
    let d = CGImageDestinationCreateWithURL(URL(fileURLWithPath: out + "/" + name + ".jpg") as CFURL, "public.jpeg" as CFString, 1, nil)!
    CGImageDestinationAddImage(d, g.makeImage()!, nil); CGImageDestinationFinalize(d)
}
