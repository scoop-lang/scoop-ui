import ScoopApp
import UIKit

final class SceneDelegate: ScoopSceneHost<GallerySceneEvents> {}

enum GallerySceneEvents: ScoopSceneEventHandling {
    static func handle(_ event: ScoopSceneEvent, in scene: UIScene, payload: AnyObject?) {
        let operation: Int32
        switch event {
        case .connect: operation = Int32(ScoopGalleryConnect)
        case .disconnect: operation = Int32(ScoopGalleryDisconnect)
        case .openURL, .notificationResponse: return
        }
        let gallery = AppDelegate.gallery
        guard let callback = gallery.scene else { return }
        let result = withExtendedLifetime(scene) {
            callback(gallery.context, Unmanaged.passUnretained(scene).toOpaque(), operation)
        }
        if result == 0 {
            NSLog("Could not handle Scoop Gallery scene event %d", operation)
        }
    }
}
