import { execFileSync } from "node:child_process"
import { copyFileSync } from "node:fs"
import { resolve } from "node:path"
import { fileURLToPath } from "node:url"

process.chdir(fileURLToPath(new URL("../", import.meta.url)))
function run(cli, ...args) {
  execFileSync(process.execPath, [resolve("packages", cli, "cli.mjs"), ...args], { stdio: "inherit" })
}
run("generator", "build", "--project", "examples/scores", "--out", "dist/scores")
run(
  "ui-generator",
  "build",
  "--project",
  "examples/widgets",
  "--out",
  "dist/widgets",
  "--resource",
  "node_modules/@expo-google-fonts/space-grotesk/700Bold/SpaceGrotesk_700Bold.ttf",
  "--resource",
  "../src/scoop.ui.component/examples/shadcn/web/fonts/Gallery-NotoSansCJKsc-Regular.otf",
)
copyFileSync(
  "../src/scoop.ui.component/examples/shadcn/web/fonts/Noto-LICENSE.txt",
  "dist/widgets/noto-license.txt",
)
copyFileSync(
  "node_modules/@expo-google-fonts/space-grotesk/LICENSE_FONT",
  "dist/widgets/space-grotesk-license.txt",
)
