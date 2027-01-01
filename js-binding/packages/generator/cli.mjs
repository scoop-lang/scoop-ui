#!/usr/bin/env node
import { parseArgs } from "node:util"
import { inspect, projectOptions, target } from "./project.mjs"
import { selectExports } from "./surface.mjs"
import { buildService } from "./service.mjs"

const {
  positionals: [command],
  values,
} = parseArgs({
  allowPositionals: true,
  options: {
    target: { type: "string", default: target },
    project: { type: "string", default: "." },
    out: { type: "string" },
    source: { type: "boolean" },
    package: { type: "string" },
  },
})
if (values.target !== target) throw Error("Only " + target + " is supported")
if (!["inspect", "build"].includes(command))
  throw Error("Usage: scoop-js inspect|build --project <library> [--out <dir>]")
const config = projectOptions(values.project, values.out)
const surface = inspect(config, { source: values.source, packageName: values.package })
const methods = selectExports(surface)
if (command === "inspect") console.log(JSON.stringify(methods, null, 2))
else {
  const result = buildService(config, surface, methods)
  console.log(
    config.out,
    result.methods.map((m) => m.name),
  )
}
