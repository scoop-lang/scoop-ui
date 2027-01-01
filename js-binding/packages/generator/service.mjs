import { join } from "node:path"
import { buildWeb, contract, copy, json, root, write } from "./project.mjs"
import { Values, encode, fields, ts, providerImports, invocation } from "./surface.mjs"

export function buildService(config, surface, exports) {
  const values = new Values(surface)
  const methods = exports.map(({ name, label, method }) => ({
    name,
    inputs: method.parameters.map((p) => ({
      name: p.name,
      type: values.type(p.type, label + "." + p.name),
      required: p.calling === "required",
    })),
    result: values.type(method.result, label + " return", true),
  }))
  const schema = { contract: contract(methods), methods }
  const cases = methods
    .map((m, i) => {
      const call = invocation(exports[i], i, m.inputs)
      return (
        "case " +
        JSON.stringify(m.name) +
        " -> { " +
        (m.result === "void" ? call + "; JsonValue.nullValue()" : encode(m.result, call)) +
        " }"
      )
    })
    .join("\n")
  const entry = `package bindings.services
import scoop.js.runtime.*
import scoop.json.*
${providerImports(exports)}
${values.imports()}
${values.helpers()}

private fun invoke(op: String, data: JsonValue): JsonValue = when (op) {
${cases}
else -> throw IllegalArgumentException(Some("Unknown method"))
}

fun main(args: Array<String>): Int = try {
    serve(args[0L], "${schema.contract}", ::invoke)
    0
} catch (error: Throwable) {
    error.printStackTrace()
    1
}
`
  buildWeb(config, "service", entry)
  const out = config.out
  json(join(out, "schema.json"), schema)
  copy(join(out, "runtime"), join(root, "packages/runtime"), ["session.mjs", "value.mjs", "client.mjs"])
  write(
    join(out, "index.mjs"),
    `import {client} from "./runtime/client.mjs"
const api=${JSON.stringify(schema)}
export function createClient(options={}) {
  return client(api, async () => (await import(options.entry ?? new URL("./service.web/app.mjs", import.meta.url))).default)
}
`,
  )
  write(
    join(out, "index.d.mts"),
    `export interface Client {
  close(): void
  readonly done: Promise<void>
${methods.map((m) => "  " + m.name + "(args" + (m.inputs.some((x) => x.required) ? "" : "?") + ": { " + fields(m.inputs) + " }): Promise<" + ts(m.result) + ">").join("\n")}
}
export declare function createClient(options?: {entry?:string | URL}): Promise<Client>
`,
  )
  json(join(out, "package.json"), {
    name: "@generated/" + config.provider.split(":")[1],
    version: config.provider.split(":")[2],
    type: "module",
    exports: { ".": { types: "./index.d.mts", import: "./index.mjs" } },
  })
  return schema
}
