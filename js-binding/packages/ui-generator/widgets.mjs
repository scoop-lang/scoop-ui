import { join } from "node:path"
import { buildWeb, contract, copy, json, root, write } from "../generator/project.mjs"
import {
  Values,
  encode,
  decode,
  fields,
  ts,
  scoop,
  invocation,
  providerImports,
} from "../generator/surface.mjs"

function ui(t, name) {
  return (
    t.kind === "nominal" && t.path.join(".") === "scoop.ui." + name && t.cone === "scoop:scoop.ui:0.2.0"
  )
}
export function isWidget(entry) {
  return ui(entry.method.result, "View")
}
const quote = JSON.stringify

function widget(entry, i, values) {
  const { method, name, label } = entry
  if (!/^[A-Z]/.test(name)) throw Error(label + ": use an uppercase component export name")
  const inputs = [],
    events = [],
    models = [],
    members = []
  const params = method.parameters.map((p, n) => {
    const where = label + "." + p.name
    const type = p.type
    const arg = { name: p.name, required: p.calling === "required" }
    if (type.kind === "function") {
      if (type.receiver || type.suspend || type.result.kind !== "unit")
        throw Error(where + ": only non-suspending Unit notifications can be UI events")
      const args = type.parameters.map((t) => values.type(t, where))
      const event = p.name.replace(/^on([A-Z])/, (_, w) => w.toLowerCase())
      if (events.some((e) => e.name === event)) throw Error(where + ": duplicate event " + event)
      events.push({ name: event, args })
      const head = args.length ? args.map((t, k) => "v" + k).join(", ") + " -> " : ""
      const body = args.map((t, k) => "add(" + encode(t, "v" + k) + ")").join("; ")
      return {
        ...arg,
        required: true,
        expr: `{ ${head}host.event(${quote(event)}, jsonArray { ${body} }) }`,
      }
    }
    if (ui(type, "Binding")) {
      if (!arg.required) throw Error(where + ": a controlled model requires an initial value")
      const value = values.type(type.arguments[0], where)
      models.push({ input: p.name })
      inputs.push({ ...arg, type: value })
      members.push(
        `private val model${n} = host.model<${scoop(value)}>(${quote(p.name)}, { v -> ${decode(value, "v")} }, { v -> ${encode(value, "v")} })`,
      )
      return { ...arg, expr: "model" + n }
    }
    const input = { ...arg, type: values.type(type, where) }
    inputs.push(input)
    return input
  })
  for (const model of models) model.primary = models.length === 1
  const spec = { name, id: values.surface.provider + "#" + name, inputs, models, events }
  const source = `private class Factory${i}(private val host: WidgetState) : Widget {
  ${members.join("\n  ")}
  public override fun render(data: JsonValue): View = ${invocation(entry, i, params)}
}`
  return { spec, source }
}

export function planWidgets(surface, exports) {
  const values = new Values(surface)
  const factories = exports.map((m, i) => widget(m, i, values))
  const specs = factories.map((f) => f.spec)
  const schema = { schema: 1, contract: contract(specs), widgets: specs }
  const source = `package bindings.widgets
import scoop.ui.View
import scoop.ui.wasm.bridge.*
import scoop.js.runtime.*
import scoop.json.*
${providerImports(exports)}
${values.imports()}
${values.helpers()}

${factories.map((f) => f.source).join("\n\n")}

fun main(args: Array<String>): Int = try {
    mountWidget(args[0L], "${schema.contract}", { name, host ->
        when (name) {
            ${specs.map((s, i) => 'case "' + s.name + '" -> Factory' + i + "(host)").join("\n            ")}
            else -> throw IllegalArgumentException(Some("Unknown widget"))
        }
    })
    0
} catch (error: Throwable) {
    error.printStackTrace()
    1
}
`
  return { schema, source }
}

function types(spec) {
  const inputs = fields(spec.inputs)
  const edits = spec.models.map(
    (m) =>
      "{field:" +
      quote(m.input) +
      "; value:" +
      ts(spec.inputs.find((p) => p.name === m.input).type) +
      "; id:number; epoch:number}",
  )
  const events = spec.events.map(
    (e) => "{name:" + quote(e.name) + "; args:[" + e.args.map(ts).join(",") + "]}",
  )
  return `export type ${spec.name}Inputs = { ${inputs} }
export declare const ${spec.name}: Definition<${spec.name}Inputs, ${edits.join(" | ") || "never"}, ${events.join(" | ") || "never"}>`
}

export function buildWidgets(config, surface, entries, resources) {
  const { out } = config
  const { schema, source } = planWidgets(surface, entries)
  buildWeb(config, "widgets", source, {
    libraries: [join(root, "src/scoop.ui.wasm.bridge")],
    extra: ['"scoop:scoop.ui" = "0.2.0"'],
    resources,
  })
  json(join(out, "schema/widgets.json"), schema)
  json(join(out, "schema/types.json"), {
    schema: 1,
    contract: schema.contract,
    types: schema.widgets.map((s) => ({
      name: s.name,
      inputs: fields(s.inputs),
      events: Object.fromEntries(
        s.events.map((e) => [e.name, e.args.map((t, i) => "arg" + i + ": " + ts(t)).join(", ")]),
      ),
    })),
  })
  const dom = join(out, "dom")
  copy(dom, join(root, "packages/dom"), ["host.mjs", "host.d.mts"])
  copy(dom, join(root, "packages/runtime"), ["session.mjs", "value.mjs"])
  write(
    join(dom, "index.mjs"),
    `export { mountWidget } from "./host.mjs"
const load = async entry => (await import(entry ?? new URL("../widgets.web/app.mjs",import.meta.url))).default
${schema.widgets.map((s) => "export const " + s.name + " = Object.freeze({load, contract:" + quote(schema.contract) + ", spec:" + quote(s) + "})").join("\n")}
`,
  )
  write(
    join(dom, "index.d.mts"),
    `import type { Definition } from "./host.mjs"
export * from "./host.mjs"
${schema.widgets.map(types).join("\n")}
`,
  )
  json(join(out, "package.json"), {
    name: "@generated/" + config.provider.split(":")[1],
    version: config.provider.split(":")[2],
    type: "module",
    exports: {
      "./dom": { types: "./dom/index.d.mts", import: "./dom/index.mjs" },
      "./schema/*": "./schema/*",
    },
  })
}
