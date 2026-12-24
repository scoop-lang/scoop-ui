"""Install an isolated cancellation probe on the supplied booted iOS simulator(s).

Pass the UDIDs of disposable iPhone and iPad simulators. Requires Xcode and Apple
silicon. The test does not select a printer or confirm a job.
"""

from pathlib import Path
import plistlib
import subprocess
import sys
import tempfile
import uuid


def run(devices, root):
    name = "PrintProbe"
    bundle = "org.scoop-lang.printing.probe-" + uuid.uuid4().hex
    app = root / (name + ".app")
    app.mkdir()
    info = dict(CFBundleName=name, CFBundleExecutable=name, CFBundleIdentifier=bundle,
                CFBundleVersion="1", CFBundlePackageType="APPL", UIDeviceFamily=[1, 2],
                MinimumOSVersion="17.0", UILaunchScreen={}, UIRequiresFullScreen=True,
                CFBundleSupportedPlatforms=["iPhoneSimulator"], DTPlatformName="iphonesimulator",
                UISupportedInterfaceOrientations=["UIInterfaceOrientationPortrait",
                                                  "UIInterfaceOrientationPortraitUpsideDown",
                                                  "UIInterfaceOrientationLandscapeLeft",
                                                  "UIInterfaceOrientationLandscapeRight"],
                UIApplicationSceneManifest=dict(UISceneConfigurations=dict(
                    UIWindowSceneSessionRoleApplication=[dict(UISceneDelegateClassName=name)])))
    (app / "Info.plist").write_bytes(plistlib.dumps(info))
    source = Path(__file__).resolve().with_name("probe.m")
    sdk = ["xcrun", "--sdk", "iphonesimulator"]
    sdkpath = subprocess.check_output([*sdk, "--show-sdk-path"], text=True).strip()
    subprocess.run([*sdk, "clang", "-target", "arm64-apple-ios17.0-simulator", "-isysroot",
                    sdkpath, "-fobjc-arc", "-Wall", "-Wextra", "-Werror", "-framework",
                    "UIKit", "-framework", "Foundation", "-framework", "CoreGraphics",
                    source, "-o", app / name], check=True)
    subprocess.run(["codesign", "-s", "-", str(app)], check=True)
    for device in devices:
        sim = ["xcrun", "simctl"]
        subprocess.run([*sim, "install", device, app], check=True)
        try:
            probe = subprocess.run([*sim, "launch", "--console", device, bundle],
                                   capture_output=True, text=True, timeout=60)
            print(device, probe.stdout, probe.stderr, flush=True)
            probe.check_returncode()
            assert "PASS UIKit" in probe.stdout
        finally:
            subprocess.run([*sim, "uninstall", device, bundle], check=True)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("Usage: python3 run.py SIMULATOR_UDID ...")
    with tempfile.TemporaryDirectory() as folder:
        run(sys.argv[1:], Path(folder))
