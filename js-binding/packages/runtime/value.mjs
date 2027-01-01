// Both the SDK and UI apply the same schema at their JS boundary.
export function convert(type, value, path, reading = false) {
  const wrong = () => {
    throw new TypeError(path + ": expected " + JSON.stringify(type))
  }
  if (type === "void") return undefined
  if (type === "bool") return typeof value === "boolean" ? value : wrong()
  if (type === "string") return typeof value === "string" ? value : wrong()
  if (type === "i32") return Number.isInteger(value) && (value | 0) === value ? value : wrong()
  if (type === "i64") {
    if (reading && typeof value === "string") value = BigInt(value)
    if (typeof value !== "bigint" || BigInt.asIntN(64, value) !== value) wrong()
    return reading ? value : value.toString()
  }
  if (type === "f32" || type === "f64") {
    if (!Number.isFinite(value) || (type === "f32" && !Number.isFinite(Math.fround(value)))) wrong()
    return value
  }
  if (type.optional) return value === null ? null : convert(type.optional, value, path, reading)
  if (type.record) {
    if (!value || typeof value !== "object" || Array.isArray(value)) wrong()
    const names = type.record.map((f) => f.name)
    if (Object.keys(value).some((k) => !names.includes(k))) wrong()
    return Object.fromEntries(
      type.record.map((f) => {
        if (!Object.hasOwn(value, f.name)) wrong()
        return [f.name, convert(f.type, value[f.name], path + "." + f.name, reading)]
      }),
    )
  }
  if (type.variants) {
    const variant = type.variants.find((v) => v.tag === value?.tag)
    if (!variant) wrong()
    const tag = variant.tag
    if (variant.style === "unit") {
      if (Object.keys(value).length !== 1) wrong()
      return { tag }
    }
    if (Object.keys(value).length !== 2) wrong()
    if (variant.style === "constructor")
      return {
        tag,
        fields: convert({ record: variant.fields }, value.fields, path + ".fields", reading),
      }
    if (!Array.isArray(value.values) || value.values.length !== variant.fields.length) wrong()
    return {
      tag,
      values: variant.fields.map((f, i) =>
        convert(f.type, value.values[i], path + ".values[" + i + "]", reading),
      ),
    }
  }
  if (type.enum) return type.enum.includes(value) ? value : wrong()
  if (type.array && Array.isArray(value)) {
    const copy = []
    for (let i = 0; i < value.length; i++) {
      if (!Object.hasOwn(value, i)) wrong()
      copy.push(convert(type.array, value[i], path + "[" + i + "]", reading))
    }
    return copy
  }
  wrong()
}

export function encodeInputs(spec, values) {
  if (!values || typeof values !== "object" || Array.isArray(values))
    throw new TypeError(spec.name + " expects named arguments")
  const result = Object.create(null)
  for (const key of Object.keys(values)) {
    if (!spec.inputs.some((p) => p.name === key))
      throw new TypeError(spec.name + ": unknown input " + key)
  }
  for (const { name, type, required } of spec.inputs) {
    const value = Object.hasOwn(values, name) ? values[name] : undefined
    if (value === undefined && !required) continue
    result[name] = convert(type, value, spec.name + "." + name)
  }
  return result
}
