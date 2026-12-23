// Read with a second implementation. A successful link against SkPDF alone
// cannot distinguish real output from a disabled backend or verify extraction.
import Foundation
import PDFKit

let document = PDFDocument(url: URL(fileURLWithPath: CommandLine.arguments[1]))!
let expected = ["First office 是", "Second e\u{301}"]
precondition(document.pageCount == expected.count)
for (index, text) in expected.enumerated() {
    let page = document.page(at: index)!
    let size = page.bounds(for: .mediaBox).size
    precondition(size == CGSize(width: 300 + index * 50, height: 180))
    let actual = page.string?.trimmingCharacters(in: .whitespacesAndNewlines)
    precondition(actual == text, "Unexpected page \(index) text: \(String(describing: actual))")
    let thumbnail = page.thumbnail(of: size, for: .mediaBox)
    let pixels = NSBitmapImageRep(data: thumbnail.tiffRepresentation!)!
    func color(_ x: Int, _ y: Int) -> NSColor {
        let px = x * pixels.pixelsWide / Int(size.width)
        let py = y * pixels.pixelsHigh / Int(size.height)
        return pixels.colorAt(x: px, y: py)!.usingColorSpace(.sRGB)!
    }
    let path = color(25, 96)
    let image = color(60, 120)
    precondition(path.redComponent < 0.1 && path.greenComponent < 0.1 && path.blueComponent < 0.1)
    precondition(image.redComponent > 0.9 && image.greenComponent < 0.3 && image.blueComponent < 0.1)
}
