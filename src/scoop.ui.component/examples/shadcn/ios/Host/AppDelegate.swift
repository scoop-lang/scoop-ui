import ScoopApp
import UIKit

@main
final class AppDelegate: UIResponder, UIApplicationDelegate {
    private(set) static var gallery = ScoopGalleryApi()

    func application(
        _ application: UIApplication,
        didFinishLaunchingWithOptions options: [UIApplication.LaunchOptionsKey: Any]?
    ) -> Bool {
        var gallery = ScoopGalleryApi()
        var error = ScoopAppError()
        let status = scoop_app_init(Unmanaged.passUnretained(application).toOpaque(), &gallery, &error)
        guard status == SCOOP_APP_INIT_OK else {
            let bytes = UnsafeBufferPointer(start: error.bytes, count: Int(error.length))
            NSLog("Scoop Gallery initialization failed: %@", String(decoding: bytes, as: UTF8.self))
            return false
        }
        Self.gallery = gallery
        return true
    }
}
