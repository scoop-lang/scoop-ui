"""Build the shared Scoop UI Gallery, package its two ARM64 libraries, and optionally run it."""

import argparse
import os
import platform
import subprocess
import tempfile
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
WORKSPACE = HERE.parents[4]
WINDOW = WORKSPACE / "src/scoop.window/native/android"
TARGET = "aarch64-linux-android"
ABI = "arm64-v8a"
MIN_API = "30"
NDK = "30.0.16248370"
BUILD_TOOLS = "36.0.0"
ACTIVITY = "org.scooplang.gallery/.MainActivity"


def run(*args):
    subprocess.run(args, check=True)


def sysroot():
    if os.environ.get("SCOOP_SYSROOT"):
        return Path(os.environ["SCOOP_SYSROOT"])
    show = subprocess.check_output(["scoopup", "show"], text=True)
    return Path(
        next(line[6:] for line in show.splitlines() if line.startswith("Root: "))
    )


def bridge(ndk, output, sdk):
    host = {"Darwin": "darwin", "Linux": "linux", "Windows": "windows"}[
        platform.system()
    ]
    clang = ndk / "toolchains/llvm/prebuilt" / (host + "-x86_64") / "bin/clang"
    include = sdk / "include"
    if not (include / "scoop_app.h").is_file():
        include = sdk / "share/scoop/include"
    run(
        clang,
        "--target=" + TARGET + MIN_API,
        "-std=c11",
        "-O2",
        "-fPIC",
        "-fvisibility=hidden",
        "-shared",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-I",
        include,
        "-I",
        WINDOW / "include",
        HERE / "native/bridge.c",
        "-L",
        output,
        "-lscoop_app",
        "-landroid",
        "-llog",
        "-Wl,-z,defs,-soname,libscoop_bridge.so",
        "-o",
        output / "libscoop_bridge.so",
    )


def package(
    android, output, work, libs, *, project=HERE, java=(), apk_name="scoop-ui-gallery"
):
    tools = android / "build-tools" / BUILD_TOOLS
    jar = android / "platforms/android-36/android.jar"
    suffix = ".bat" if os.name == "nt" else ""
    classes = work / "classes"
    classes.mkdir()
    run(
        "javac",
        "-encoding",
        "UTF-8",
        "-source",
        "8",
        "-target",
        "8",
        "-bootclasspath",
        os.pathsep.join(map(str, (jar, tools / "core-lambda-stubs.jar"))),
        "-Xlint:all,-options,-deprecation",
        "-Werror",
        "-d",
        classes,
        *sorted((WINDOW / "java").glob("*.java")),
        *sorted((HERE / "java").glob("*.java")),
        *java,
    )
    run(
        tools / ("d8" + suffix),
        "--min-api",
        MIN_API,
        "--lib",
        jar,
        "--output",
        work,
        *sorted(classes.rglob("*.class")),
    )
    raw = work / "raw.apk"
    run(
        tools / "aapt2",
        "link",
        "-I",
        jar,
        "--manifest",
        project / "AndroidManifest.xml",
        "-o",
        raw,
    )
    with zipfile.ZipFile(raw, "a", compression=zipfile.ZIP_STORED) as apk:
        apk.write(work / "classes.dex", "classes.dex")
        for lib in ("libscoop_app.so", "libscoop_bridge.so"):
            apk.write(libs / lib, f"lib/{ABI}/{lib}")
    aligned = work / "aligned.apk"
    run(tools / "zipalign", "-P", "16", "4", raw, aligned)
    # A project-local debug key keeps adb install -r usable between builds.
    key = output / "gallery-debug.p12"
    if not key.exists():
        run(
            "keytool",
            "-genkeypair",
            "-alias",
            "androiddebugkey",
            "-storetype",
            "PKCS12",
            "-keyalg",
            "RSA",
            "-keysize",
            "2048",
            "-validity",
            "10000",
            "-dname",
            "CN=Android Debug,O=Android,C=US",
            "-keystore",
            key,
            "-storepass",
            "android",
            "-keypass",
            "android",
        )
    result = output / f"{apk_name}.apk"
    run(
        tools / ("apksigner" + suffix),
        "sign",
        "--ks",
        key,
        "--ks-pass",
        "pass:android",
        "--out",
        result,
        aligned,
    )
    run(tools / ("apksigner" + suffix), "verify", result)
    run(tools / "zipalign", "-c", "-P", "16", "4", result)
    return result


def main(
    *,
    project=HERE,
    java=(),
    activity=ACTIVITY,
    apk_name="scoop-ui-gallery",
    directory="android-gallery",
    description=__doc__,
):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument(
        "--offline", action="store_true", help="use only local Scoop package metadata"
    )
    parser.add_argument(
        "--run", action="store_true", help="install and launch the APK via adb"
    )
    parser.add_argument("--serial", help="adb device serial for --run")
    options = parser.parse_args()
    sdk = sysroot()
    android = Path(
        os.environ.get("ANDROID_HOME")
        or os.environ.get("ANDROID_SDK_ROOT")
        or Path.home() / "Library/Android/sdk"
    )
    ndk = Path(os.environ.get("ANDROID_NDK_HOME", android / "ndk" / NDK))
    output = WORKSPACE / "target" / directory
    output.mkdir(parents=True, exist_ok=True)
    libs = output / "lib" / ABI
    libs.mkdir(parents=True, exist_ok=True)
    driver = "sco" if os.name == "nt" else "scoop"
    run(
        driver,
        "build",
        project,
        "--sysroot",
        sdk,
        "--release",
        "--target",
        TARGET,
        "--soname",
        "libscoop_app.so",
        "-o",
        libs / "libscoop_app.so",
        *(["--offline"] if options.offline else []),
    )
    bridge(ndk, libs, sdk)
    with tempfile.TemporaryDirectory(dir=output) as temporary:
        result = package(
            android,
            output,
            Path(temporary),
            libs,
            project=project,
            java=java,
            apk_name=apk_name,
        )
    print(result, flush=True)
    if options.run:
        adb = [android / "platform-tools/adb"]
        if options.serial:
            adb += ["-s", options.serial]
        run(*adb, "install", "--no-incremental", "-r", result)
        run(*adb, "shell", "am", "start", "-W", "-n", activity)


if __name__ == "__main__":
    main()
