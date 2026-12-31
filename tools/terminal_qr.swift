// Show the public URL only. The temporary access code is entered separately.
import Foundation
import CoreImage
let generator = CIFilter(name: "CIQRCodeGenerator")!
generator.setValue(Data(CommandLine.arguments[1].utf8), forKey:"inputMessage")
generator.setValue("M",forKey:"inputCorrectionLevel")
let qr=generator.outputImage!
let w=Int(qr.extent.width)
var pixels=[UInt8](repeating:255,count:w*w)
CIContext(options:[.useSoftwareRenderer:true]).render(qr,toBitmap:&pixels,rowBytes:w,bounds:qr.extent,format:.L8,colorSpace:CGColorSpaceCreateDeviceGray())
guard pixels.contains(where: {$0<128}) else {exit(1)}
func white(_ x:Int,_ y:Int)->Bool {
    if x<0 || x>=w || y<0 || y>=w {return true}
    return pixels[y*w+x]>127
}
for y in stride(from:-4,to:w+4,by:2){
    var row=""
    for x in -4..<(w+4) {
        row += white(x,y) ? (white(x,y+1) ? "█":"▀") : (white(x,y+1) ? "▄":" ")
    }
    print("\u{001B}[97;40m"+row+"\u{001B}[0m")
}
