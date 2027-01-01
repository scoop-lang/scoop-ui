import { readFileSync, writeFileSync, mkdirSync, copyFileSync } from "node:fs"
import { join, resolve } from "node:path"
import { fileURLToPath } from "node:url"
const read = (path) => JSON.parse(readFileSync(path, "utf8"))
const cap = (name) => name[0].toUpperCase() + name.slice(1)

function declaration(spec, types) {
  const slots = new Set([
    "key",
    "ref",
    "className",
    "style",
    "hostProps",
    "entry",
    "renderer",
    "onError",
  ])
  function reserve(key) {
    if (slots.has(key)) throw Error(spec.name + ": React prop collision: " + key)
    slots.add(key)
    return key
  }
  const callbacks = []
  for (const p of spec.inputs) reserve(p.name)
  for (const model of spec.models) {
    const handler = reserve(model.primary ? "onChange" : "on" + cap(model.input) + "Change")
    callbacks.push(
      handler + "(value: DOM." + spec.name + "Inputs[" + JSON.stringify(model.input) + "]): void",
    )
  }
  for (const event of spec.events) {
    const handler = reserve("on" + cap(event.name))
    const signature = types.events[event.name]
    callbacks.push(handler + "?: (" + signature + ") => void")
  }
  return `export type ${spec.name}Props = DOM.${spec.name}Inputs & HostProps & {
  ${callbacks.join("\n  ")}
}
export declare const ${spec.name}: React.ForwardRefExoticComponent<${spec.name}Props & React.RefAttributes<WidgetHandle>>
`
}

export function generateReact(from, out = join(from, "react")) {
  if (resolve(from) === resolve(out))
    throw Error("Choose a separate output directory for the React package")
  const schema = read(join(from, "schema/widgets.json"))
  const types = read(join(from, "schema/types.json"))
  if (schema.schema !== 1 || types.schema !== 1 || schema.contract !== types.contract)
    throw Error("Unsupported or mismatched widget schema")
  const local = join(from, "react") === out
  const manifest = read(join(from, "package.json"))
  const dom = local ? "../dom/index.mjs" : manifest.name + "/dom"
  const decl = schema.widgets.map((s) =>
    declaration(
      s,
      types.types.find((t) => t.name === s.name),
    ),
  )
  mkdirSync(out, { recursive: true })
  copyFileSync(fileURLToPath(new URL("runtime.mjs", import.meta.url)), join(out, "runtime.mjs"))
  writeFileSync(
    join(out, "index.mjs"),
    `"use client"
import * as DOM from "${dom}"
import { component } from "./runtime.mjs"
${schema.widgets.map((s) => "export const " + s.name + " = component(DOM." + s.name + ", DOM.mountWidget)").join("\n")}
`,
  )
  writeFileSync(
    join(out, "index.d.mts"),
    `import type * as React from "react"
import type * as DOM from "${dom}"
export interface WidgetHandle {focus():void; readonly ready:Promise<void> | undefined}
export type HostProps = DOM.MountOptions & {
  style?: React.CSSProperties
  className?: string
  hostProps?: Omit<React.HTMLAttributes<HTMLDivElement>,"children" | "dangerouslySetInnerHTML" | "className" | "style">
  onError?: (error:unknown)=>void
}
${decl.join("\n")}
`,
  )
  const peerDependencies = { react: "^18.0.0 || ^19.0.0" }
  const entry = { types: "./index.d.mts", import: "./index.mjs" }
  const pkg = local
    ? {
        ...manifest,
        exports: {
          ...manifest.exports,
          "./react": { types: "./react/index.d.mts", import: "./react/index.mjs" },
        },
        peerDependencies,
        peerDependenciesMeta: { react: { optional: true } },
      }
    : {
        name: manifest.name + "-react",
        version: manifest.version,
        type: "module",
        exports: { ".": entry },
        peerDependencies,
        dependencies: { [manifest.name]: manifest.version },
      }
  writeFileSync(join(local ? from : out, "package.json"), JSON.stringify(pkg, null, 2) + "\n")
}
