#!/usr/bin/env node
import { parseArgs } from "node:util"
import { resolve, join } from "node:path"
const {
  positionals: [command, adapter],
  values,
} = parseArgs({
  allowPositionals: true,
  options: {
    target: { type: "string" },
    project: { type: "string", default: "." },
    out: { type: "string" },
    source: { type: "boolean" },
    package: { type: "string" },
    resource: { type: "string", multiple: true, default: [] },
    from: { type: "string" },
  },
})
if (command === "generate" && adapter === "react" && values.from) {
  const { generateReact } = await import("../react/generate.mjs")
  generateReact(resolve(values.from), values.out && resolve(values.out))
} else if (command === "build") {
  const { projectOptions, inspect, target } = await import("../generator/project.mjs")
  if (values.target && values.target !== target) throw Error("Only " + target + " is supported")
  const { selectExports } = await import("../generator/surface.mjs")
  const { buildService } = await import("../generator/service.mjs")
  const { isWidget, buildWidgets } = await import("./widgets.mjs")
  const config = projectOptions(values.project, values.out)
  const surface = inspect(config, { source: values.source, packageName: values.package })
  const exports = selectExports(surface)
  const widgets = exports.filter(isWidget)
  if (!widgets.length) throw Error("No View factories found")
  buildWidgets(config, surface, widgets, values.resource)
  const services = exports.filter((m) => !isWidget(m))
  if (services.length) buildService({ ...config, out: join(config.out, "api") }, surface, services)
  console.log(
    config.out,
    widgets.map((w) => w.name),
  )
} else throw Error("Use build --project <library> --out <package> or generate react --from <package>")
