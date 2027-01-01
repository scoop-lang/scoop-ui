const reserved = new Set(["then", "constructor", "__proto__", "prototype", "done", "close"])
const identifier = /^[A-Za-z_][A-Za-z_0-9]*$/
const quote = JSON.stringify

export function selectExports(surface) {
  const result = [],
    names = new Map(),
    ids = new Set()
  let annotationId
  for (const { path, candidates } of surface.items)
    for (const c of candidates) {
      if (c.type?.category !== "object") continue
      for (const method of c.methods) {
        if (method.inherited || ids.has(method.id)) continue
        const marker = method.annotations.find(
          (a) =>
            a.name === "JsExport" &&
            a.package === "scoop.js" &&
            a.declaringCone === "scoop:scoop.js:0.1.0",
        )
        if (!marker) continue
        if (annotationId && annotationId !== marker.id) throw Error("Inconsistent JsExport identity")
        annotationId = marker.id
        ids.add(method.id)
        const name = marker.arguments.find((a) => a.name === "name")?.value.value || method.name
        const label = path + "." + method.name
        const problem = (reason) => {
          throw Error(label + ": " + reason)
        }
        if (!identifier.test(name) || reserved.has(name)) problem("invalid JS name " + name)
        if (names.has(name)) problem("duplicate JS name " + name + " with " + names.get(name))
        if (
          method.suspend ||
          method.typeParameters.length ||
          method.contextParameters.length ||
          method.safety !== "safe" ||
          method.kind !== "function" ||
          method.receiver?.declaration?.id !== c.type.declaration.id
        )
          problem("export a safe, non-generic, synchronous object method")
        for (const p of method.parameters) {
          if (!identifier.test(p.name) || p.name === "__proto__" || p.calling === "vararg")
            problem("unsupported parameter " + p.name)
        }
        names.set(name, label)
        result.push({ name, path, label, method })
      }
    }
  if (!result.length) throw Error(surface.provider + ": no @JsExport methods on public objects")
  return result.sort((a, b) => (a.name < b.name ? -1 : 1))
}

const scalar = {
  Int: "i32",
  Long: "i64",
  Double: "f64",
  Float: "f32",
  String: "string",
  Boolean: "bool",
}
export class Values {
  constructor(surface) {
    this.surface = surface
    this.named = new Map()
    this.resolving = new Set()
  }
  type(t, location, result = false) {
    if (result && t.kind === "unit") return "void"
    const path = t.path?.join(".")
    if (t.core && t.kind === "nominal") {
      if (Object.hasOwn(scalar, path)) return scalar[path]
      if (path === "Array") return { array: this.type(t.arguments[0], location) }
      if (path === "Option") {
        const optional = this.type(t.arguments[0], location)
        if (optional.optional) throw Error(location + ": nested Option is ambiguous in JavaScript")
        return { optional }
      }
    }
    if (["enum", "struct"].includes(t.category) && !t.core && !t.arguments.length) {
      if (this.resolving.has(path))
        throw Error(location + ": recursive data " + path + " cannot be copied")
      if (this.named.has(path)) return this.named.get(path)
      this.resolving.add(path)
      const decl = this.surface.type(t)
      const field = (f) => ({
        name: f.name,
        type: this.type(f.type, location + "." + f.name),
        required: true,
      })
      let type
      if (t.category === "struct") {
        const ctor = decl.constructors.find((c) => c.style === "primary")
        if (
          !ctor ||
          ctor.parameters.length !== decl.fields.length ||
          !ctor.parameters.every((p, i) => p.name === decl.fields[i].name)
        )
          throw Error(
            location + ": " + path + " needs a public primary constructor matching every field",
          )
        type = { record: decl.fields.map(field) }
      } else if (decl.variants.length && decl.variants.every((v) => v.style === "unit")) {
        type = { enum: decl.variants.map((v) => v.name) }
      } else {
        type = {
          variants: decl.variants.map((v) => ({
            tag: v.name,
            style: v.style,
            fields: v.fields.map(field),
          })),
        }
      }
      type.name = "Value" + this.named.size
      this.named.set(path, type)
      this.resolving.delete(path)
      return type
    }
    throw Error(
      location + ": cannot copy " + (path ?? t.kind) + " across JS. Expose plain values in a wrapper.",
    )
  }
  imports() {
    return Array.from(this.named, ([path, t]) => "import " + path + " as " + t.name).join("\n")
  }
  helpers() {
    return Array.from(this.named.values(), namedHelpers).join("\n")
  }
}

function namedHelpers(t) {
  if (t.enum) return ""
  function ctor(target, fields, access) {
    return target + "(" + fields.map((f, i) => decode(f.type, access(f, i))).join(", ") + ")"
  }
  function obj(fields, access) {
    return (
      "jsonObject { " +
      fields
        .map((f, i) => "add(" + quote(f.name) + ", " + encode(f.type, access(f, i)) + ")")
        .join("; ") +
      " }"
    )
  }
  let reader, writer
  if (t.record) {
    reader = ctor(t.name, t.record, (f) => "data[" + quote(f.name) + "]!!")
    writer = obj(t.record, (f) => "value." + f.name)
  } else {
    reader =
      'when (data["tag"]!!.asString()) { ' +
      t.variants
        .map((v) => {
          const target = t.name + "." + v.tag
          const call =
            v.style === "unit"
              ? target
              : ctor(target, v.fields, (f, i) =>
                  v.style === "positional"
                    ? 'data["values"]!![' + i + "L]"
                    : 'data["fields"]!![' + quote(f.name) + "]!!",
                )
          return "case " + quote(v.tag) + " -> " + call
        })
        .join("; ") +
      "; else -> throw IllegalArgumentException() }"
    writer =
      "when (value) { " +
      t.variants
        .map((v) => {
          const args =
            v.style === "unit" ? "" : "(" + v.fields.map((f, i) => "val part" + i).join(", ") + ")"
          let body = 'add("tag", JsonValue.fromString(' + quote(v.tag) + "))"
          if (v.style === "positional")
            body +=
              '; add("values", jsonArray { ' +
              v.fields.map((f, i) => "add(" + encode(f.type, "part" + i) + ")").join("; ") +
              " })"
          if (v.style === "constructor")
            body += '; add("fields", ' + obj(v.fields, (f, i) => "part" + i) + ")"
          return "case " + t.name + "." + v.tag + args + " -> jsonObject { " + body + " }"
        })
        .join("; ") +
      " }"
  }
  return (
    "private fun read" +
    t.name +
    "(data: JsonValue): " +
    t.name +
    " = " +
    reader +
    "\n" +
    "private fun write" +
    t.name +
    "(value: " +
    t.name +
    "): JsonValue = " +
    writer +
    "\n"
  )
}
export function ts(t) {
  if (typeof t === "string")
    return { bool: "boolean", string: "string", i64: "bigint", void: "void" }[t] ?? "number"
  if (t.array) return "ReadonlyArray<" + ts(t.array) + ">"
  if (t.optional) return ts(t.optional) + " | null"
  if (t.record) return "Readonly<{" + fields(t.record) + "}>"
  if (t.variants)
    return t.variants
      .map((v) => {
        const data =
          v.style === "unit"
            ? ""
            : v.style === "positional"
              ? "; values: readonly [" + v.fields.map((f) => ts(f.type)).join(", ") + "]"
              : "; fields: Readonly<{ " + fields(v.fields) + " }>"
        return "{tag: " + quote(v.tag) + data + "}"
      })
      .join(" | ")
  return t.enum.map((n) => quote(n)).join(" | ")
}
export function scoop(t) {
  if (typeof t === "string") return Object.keys(scalar).find((k) => scalar[k] === t)
  if (t.array) return "Array<" + scoop(t.array) + ">"
  if (t.optional) return scoop(t.optional) + "?"
  return t.name
}
export function decode(t, x, depth = 0) {
  if (t.record || t.variants) return "read" + t.name + "(" + x + ")"
  if (t === "i32") return "intValue(" + x + ")"
  if (t === "i64") return "Json.parse(" + x + ".asString()).asLong()"
  if (typeof t === "string") return x + ".as" + scoop(t) + "()"
  if (t.enum)
    return (
      "when (" +
      x +
      ".asString()) { " +
      t.enum.map((n) => "case " + quote(n) + " -> " + t.name + "." + n).join("; ") +
      "; else -> throw IllegalArgumentException() }"
    )
  const arg = "item" + depth
  return (
    (t.array ? "readArray" : "readOptional") +
    "<" +
    scoop(t.array ?? t.optional) +
    ">(" +
    x +
    ") { " +
    arg +
    " -> " +
    decode(t.array ?? t.optional, arg, depth + 1) +
    " }"
  )
}
export function encode(t, x, depth = 0) {
  if (t.record || t.variants) return "write" + t.name + "(" + x + ")"
  if (t === "i32") return "JsonValue.fromLong((" + x + ").toLong())"
  if (t === "i64") return "JsonValue.fromString((" + x + ").toString())"
  if (typeof t === "string") return "JsonValue.from" + scoop(t) + "(" + x + ")"
  if (t.enum)
    return (
      "JsonValue.fromString(when (" +
      x +
      ") { " +
      t.enum.map((n) => "case " + t.name + "." + n + " -> " + quote(n)).join("; ") +
      " })"
    )
  const arg = "item" + depth
  return (
    (t.array ? "writeArray" : "writeOptional") +
    "<" +
    scoop(t.array ?? t.optional) +
    ">(" +
    x +
    ") { " +
    arg +
    " -> " +
    encode(t.array ?? t.optional, arg, depth + 1) +
    " }"
  )
}
export function fields(inputs) {
  return inputs.map((p) => p.name + (p.required ? "" : "?") + ": " + ts(p.type)).join("; ")
}
export function providerImports(methods) {
  return methods.map(({ path }, i) => "import " + path + " as Source" + i).join("\n")
}

// Named-argument branches leave default evaluation entirely on the Scoop side.
export function invocation(method, index, params, object = "data") {
  const defaults = params.filter((p) => !p.required)
  if (defaults.length > 10)
    throw Error(method.label + ": too many independent defaults. Expose a smaller wrapper.")
  function walk(i, args) {
    if (i === params.length)
      return "Source" + index + "." + method.method.name + "(" + args.join(", ") + ")"
    const p = params[i],
      name = quote(p.name)
    const code = p.expr ?? decode(p.type, object + "[" + name + "]!!")
    const yes = walk(i + 1, [...args, p.name + " = " + code])
    if (p.required) return yes
    return (
      "if (" + object + ".containsKey(" + name + ")) { " + yes + " } else { " + walk(i + 1, args) + " }"
    )
  }
  const call = walk(0, [])
  if (process.env.SCOOP_JS_REPORT)
    console.error(
      method.label + " " + 2 ** defaults.length + " branches, " + Buffer.byteLength(call) + " bytes",
    )
  return call
}
