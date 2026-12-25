"""Build the Android print preview and PTY example with the Gallery's Activity and JNI host."""

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SRC = HERE.parents[1] / "src"
ACTIVITY = "org.scooplang.printdemo/org.scooplang.gallery.MainActivity"

if __name__ == "__main__":
    sys.path.insert(0, str(SRC / "scoop.ui.component/examples/shadcn/android"))
    import build

    build.main(
        project=HERE,
        java=[SRC / "scoop.printing.ui/native/android/java/ScoopPrint.java"],
        activity=ACTIVITY,
        apk_name="scoop-print-terminal",
        directory="android-print-terminal",
        description=__doc__,
    )
