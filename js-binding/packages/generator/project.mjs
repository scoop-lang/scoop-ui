import { mkdirSync, readFileSync, writeFileSync, symlinkSync, rmSync, copyFileSync } from "node:fs"
import { spawnSync } from "node:child_process"
import { resolve, join, dirname, relative } from "node:path"
import { fileURLToPath } from "node:url"
import { createHash } from "node:crypto"
import { parse } from "smol-toml"

export const target = "wasm32-unknown-wasmgc"
export const root = fileURLToPath(new URL("../../", import.meta.url))
const quote = JSON.stringify
export const contract = (data) => createHash("sha256").update(quote(data)).digest("hex").slice(0, 24)
export function write(path, text) {
  mkdirSync(dirname(path), { recursive: true })
  writeFileSync(path, text)
}
export function json(path, data) {
  write(path, JSON.stringify(data, null, 2) + "\n")
}
export function copy(dir, source, files) {
  mkdirSync(dir, { recursive: true })
  for (const name of files) copyFileSync(join(source, name), join(dir, name))
}
function run(cmd, args) {
  const { status, error, stdout, stderr } = spawnSync(cmd, args, {
    encoding: "utf8",
    maxBuffer: 128 * 1024 * 1024,
  })
  if (error) throw error
  if (status !== 0) throw Error([cmd, ...args].join(" ") + "\n" + (stderr || stdout).slice(-6000))
  return { stdout, stderr }
}
function manifest(name, dependencies) {
  return [
    "schema = 1",
    "[cone]",
    'group = "bindings"',
    "name = " + quote(name),
    'kind = "executable"',
    'version = "0.1.0"',
    'supported-targets = ["' + target + '"]',
    "[dependencies]",
    ...dependencies,
    "",
  ].join("\n")
}
function dependency(project, dir) {
  const { cone } = parse(readFileSync(join(project, "Cone.toml"), "utf8"))
  return (
    quote(cone.group + ":" + cone.name) +
    " = { version = " +
    quote(cone.version) +
    ", path = " +
    quote(relative(dir, project)) +
    " }"
  )
}

export function projectOptions(project, out) {
  project = resolve(project)
  const { cone } = parse(readFileSync(join(project, "Cone.toml"), "utf8"))
  if (cone.kind !== "library") throw Error("The binding provider must be a library Cone")
  const work = resolve(project, "target/js-binding")
  const cache = resolve(root, "target/cache")
  const provider = [cone.group, cone.name, cone.version].join(":")
  return { project, provider, work, cache, out: resolve(out ?? join(project, "dist")) }
}

// A consumer of the exact .slib sees the same public surface without loading the UI source tree.
export function inspect(config, { source = false, packageName } = {}) {
  const { project, work, provider, cache } = config
  const dir = join(work, source ? "source" : "artifact")
  const file = join(dir, "src/main.scoop")
  write(file, "package bindings.inspect\n")
  const args = ["--target", target]
  if (source) write(join(dir, "Cone.toml"), manifest("inspect", [dependency(project, dir)]))
  else {
    const result = run("scoop", [
      "build",
      project,
      ...args,
      "--emit-slib",
      "--release",
      "--cache-dir",
      cache,
      "--lockfile",
      join(work, "provider.lock"),
      "--message-format",
      "json",
    ])
    const artifact = (result.stderr + "\n" + result.stdout)
      .split("\n")
      .filter((x) => x.startsWith("{"))
      .map((x) => JSON.parse(x))
      .find((x) => x.kind === "artifact" && x.schema === 2)
    if (!artifact) throw Error("Scoop did not return an artifact build record")
    const search = join(dir, "dependencies")
    mkdirSync(search, { recursive: true })
    for (const {
      coordinate: { group, name, version },
      path,
    } of artifact.dependencies) {
      if (group === "scoop" && name === "scoop.core") continue
      const link = join(search, group, name, version, "cone.slib")
      mkdirSync(dirname(link), { recursive: true })
      rmSync(link, { force: true })
      symlinkSync(resolve(path), link)
    }
    const { group, name, version } = artifact.root.coordinate
    write(
      join(dir, "Cone.toml"),
      manifest("inspect", [
        quote(group + ":" + name) +
          " = {version=" +
          quote("=" + version) +
          ", artifact=" +
          quote(artifact.output) +
          "}",
      ]),
    )
    args.push("--cone-path", search)
  }
  run("scoop", ["pm", "resolve", dir, ...args, ...(source ? [] : ["--offline"])])
  function members(extra) {
    const { stdout } = run("scoop-lsp", [
      "query",
      "members",
      file,
      "--project",
      dir,
      ...args,
      "--provider",
      provider,
      "--purpose",
      "production",
      "--format",
      "json",
      ...extra,
    ])
    const { schema, status, result, diagnostics } = JSON.parse(stdout)
    if (
      schema !== 2 ||
      status !== "ok" ||
      result.schema !== 1 ||
      result.provider !== provider ||
      result.target !== target
    )
      throw Error(
        "Cannot inspect " + provider + " (" + status + ") " + quote(diagnostics).slice(0, 1300),
      )
    return result.items
  }
  const items = members(packageName ? ["--package", packageName] : [])
  const types = new Map()
  for (const { candidates } of items)
    for (const c of candidates) if (c.type?.declaration) types.set(c.type.declaration.id, c)
  return {
    provider,
    items,
    type(t) {
      if (!types.has(t.declaration.id)) {
        const [item] = members(["--type", quote(t)])
        if (item.candidates.length !== 1) throw Error("Cannot resolve " + t.path.join("."))
        types.set(t.declaration.id, item.candidates[0])
      }
      return types.get(t.declaration.id)
    },
  }
}

export function buildWeb(config, name, entry, { libraries = [], extra = [], resources = [] } = {}) {
  const { project, work, out, cache } = config
  const dir = join(work, name)
  const deps = [project, join(root, "src/scoop.js.runtime"), ...libraries].map((lib) =>
    dependency(lib, dir),
  )
  deps.push('"scoop:scoop.json" = "0.2.0"', ...extra)
  write(join(dir, "Cone.toml"), manifest(name, deps))
  write(join(dir, "src/main.scoop"), entry)
  console.log(name + ": " + Buffer.byteLength(entry) + " bytes of generated Scoop")
  mkdirSync(out, { recursive: true })
  const flags = ["--target", target, "--release", "--cache-dir", cache]
  run("scoop", ["check", dir, ...flags])
  run("scoop", [
    "build",
    dir,
    ...flags,
    "--locked",
    ...resources.flatMap((file) => ["--web-resource", resolve(file)]),
    "-o",
    join(out, name + ".web"),
  ])
}
