import { build } from "esbuild"
import { compile } from "svelte/compiler"
import { readFileSync, copyFileSync, cpSync, mkdirSync, readdirSync } from "node:fs"
import { generateReact } from "../packages/react/generate.mjs"
import { resolve } from "node:path"

const out = "dist/site"
mkdirSync(out + "/assets", { recursive: true })
generateReact(resolve("dist/widgets"))
for (const [folder, path] of [
  ["widgets", "widgets.web"],
  ["scores", "service.web"],
])
  cpSync("dist/" + folder + "/" + path, out + "/" + path, { recursive: true })
for (const file of ["index.html", "icon.svg"]) copyFileSync("demo/" + file, out + "/" + file)
for (const pkg of ["manrope", "space-grotesk"]) {
  const base = "node_modules/@fontsource-variable/" + pkg
  copyFileSync(base + "/files/" + pkg + "-latin-wght-normal.woff2", out + "/assets/" + pkg + ".woff2")
  copyFileSync(base + "/LICENSE", out + "/assets/" + pkg + "-license.txt")
}
copyFileSync(
  "node_modules/@expo-google-fonts/space-grotesk/LICENSE_FONT",
  out + "/assets/space-grotesk-ttf-license.txt",
)
copyFileSync(
  "../src/scoop.ui.component/examples/shadcn/web/fonts/Noto-LICENSE.txt",
  out + "/assets/noto-license.txt",
)
const licenses = out + "/licenses"
mkdirSync(licenses, { recursive: true })
for (const dir of ["..", "../vendor/skia", "../src/scoop.ui.component", "../src/scoop.window"]) {
  for (const file of readdirSync(dir)) {
    if (/LICENSE|NOTICE/.test(file)) copyFileSync(dir + "/" + file, licenses + "/" + file)
  }
}
for (const pkg of ["react", "react-dom", "scheduler", "lucide-react", "vue", "svelte"]) {
  const license = pkg === "svelte" ? "LICENSE.md" : "LICENSE"
  copyFileSync("node_modules/" + pkg + "/" + license, licenses + "/" + pkg + ".txt")
}
const options = {
  bundle: true,
  external: ["*.woff2"],
  format: "esm",
  outdir: out + "/assets",
  minify: !process.env.DEV,
  jsx: "automatic",
  conditions: ["browser"],
  target: "es2022",
  define: {
    "process.env.NODE_ENV": JSON.stringify(process.env.DEV ? "development" : "production"),
    __VUE_OPTIONS_API__: "true",
    __VUE_PROD_DEVTOOLS__: "false",
    __VUE_PROD_HYDRATION_MISMATCH_DETAILS__: "false",
  },
  plugins: [
    {
      name: "svelte",
      setup(b) {
        b.onLoad({ filter: /\.svelte$/ }, ({ path }) => ({
          contents: compile(readFileSync(path, "utf8"), { filename: path, generate: "client" }).js.code,
        }))
      },
    },
  ],
}
// Independent adapter bundles ensure a Vue or Svelte consumer never needs React.
for (const [name, path] of Object.entries({
  app: "demo/app.jsx",
  vue: "demo/vue.mjs",
  svelte: "demo/svelte.mjs",
  dom: "demo/dom.mjs",
})) {
  const result = await build({ ...options, entryPoints: { [name]: path }, metafile: true })
  if (name !== "app" && Object.keys(result.metafile.inputs).some((f) => /\/(react|react-dom)\//.test(f)))
    throw new Error("React dependency in " + name)
}
