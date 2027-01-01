import test from "node:test"
import assert from "node:assert/strict"
import { execFileSync } from "node:child_process"
import { mkdtempSync, readFileSync, writeFileSync, rmSync, existsSync } from "node:fs"
import { join, resolve } from "node:path"
import { tmpdir } from "node:os"
import { generateReact } from "../packages/react/generate.mjs"

test("packed SDK and DOM work in a clean project without any framework", (t) => {
  const dir = mkdtempSync(join(tmpdir(), "scoop-consumer-"))
  t.after(() => rmSync(dir, { recursive: true, force: true }))
  const run = (cmd, ...args) => execFileSync(cmd, args, { cwd: dir, encoding: "utf8", timeout: 60000 })
  writeFileSync(join(dir, "package.json"), JSON.stringify({ private: true, type: "module" }))
  for (const pkg of ["widgets", "scores"]) {
    const [info] = JSON.parse(
      run("npm", "pack", resolve("dist", pkg), "--json", "--ignore-scripts", "--offline"),
    )
    assert.ok(info.files.some((f) => f.path.endsWith(".web/app.wasm")))
    console.log(pkg, info.size, "bytes packed,", info.unpackedSize, "bytes unpacked")
    run(
      "npm",
      "install",
      "--ignore-scripts",
      "--offline",
      "--no-audit",
      "--no-fund",
      "./" + info.filename,
    )
  }
  assert.ok(!existsSync(join(dir, "node_modules/react")))
  const base = join(dir, "node_modules/@generated/widgets")
  const manifest = readFileSync(join(base, "package.json"), "utf8")
  assert.throws(() => generateReact(base, base), /separate/)
  generateReact(base, join(dir, "adapter"))
  assert.equal(readFileSync(join(base, "package.json"), "utf8"), manifest)
  assert.match(readFileSync(join(dir, "adapter/index.mjs"), "utf8"), /@generated\/widgets\/dom/)
  writeFileSync(
    join(dir, "main.mts"),
    `import {Rating, mountWidget} from "@generated/widgets/dom"
import {createClient} from "@generated/scores"
function attach(host:HTMLElement){
  return mountWidget(host,Rating,{inputs:{value:3},onEdit:change=>change.value.toFixed()})
}
const c=await createClient()
console.log(Rating.spec.name,await c.percent({value:4}))
c.close()
await c.done
`,
  )
  run(
    process.execPath,
    resolve("node_modules/typescript/bin/tsc"),
    "--strict",
    "--noEmit",
    "--module",
    "NodeNext",
    "--target",
    "ES2022",
    "main.mts",
  )
  assert.equal(run(process.execPath, "main.mts").trim(), "Rating 80")
})
