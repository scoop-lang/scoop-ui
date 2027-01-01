import test from "node:test"
import assert from "node:assert/strict"
import { createClient } from "../dist/scores/index.mjs"
import { startSession } from "../packages/runtime/session.mjs"
import { inspect, projectOptions } from "../packages/generator/project.mjs"
import { selectExports, Values } from "../packages/generator/surface.mjs"

test("a generated Wasm GC client runs without any browser or UI host", async (t) => {
  assert.equal(typeof document, "undefined")
  const [a, b] = await Promise.all([createClient(), createClient()])
  t.after(async () => {
    a.close()
    b.close()
    await Promise.all([a.done, b.done])
  })
  assert.equal(a.helper, undefined)
  assert.equal(await a.percent({ value: 4 }), 80)
  assert.equal(await a.percent({ value: 3, scale: "Inverted" }), 40)
  assert.equal(await a.percent({ value: 2, maximum: 4 }), 50)
  for (const message of ["", null, "café • 你好 🌙\u0000x"])
    assert.equal(await a.echo({ message }), message)
  for (const value of [-(2n ** 63n), 0n, 2n ** 63n - 1n]) assert.equal(await a.wide({ value }), value)
  assert.deepEqual(await a.reverse({ values: [] }), [])
  assert.deepEqual(
    await a.reverse({ values: [-2147483648, 1, 2147483647] }),
    [2147483647, 1, -2147483648],
  )
  await assert.rejects(a.percent({ value: 2, maximum: 0 }), {
    code: "SCOOP",
    message: "maximum must be positive",
  })
  assert.equal(await a.percent({ value: 0 }), 0)
  assert.equal(await a.noop(), undefined)
  const sample = { label: "µ／温度", value: 1.125 }
  assert.deepEqual(await a.samples({ items: [sample] }), [sample])
  for (const item of [
    { tag: "Missing" },
    { tag: "Valid", values: [sample] },
    { tag: "Failed", fields: { code: 17, reason: "x" } },
  ])
    assert.deepEqual(await a.reading({ item }), item)
  const pending = a.percent({ value: 2 })
  a.close()
  a.close()
  await assert.rejects(pending, { code: "CLOSED" })
  await assert.rejects(a.percent({ value: 1 }), { code: "CLOSED" })
  const inputs = Array.from({ length: 50 }, (_, i) => "msg-" + i)
  assert.deepEqual(await Promise.all(inputs.map((message) => b.echo({ message }))), inputs)
  assert.equal(globalThis[Symbol.for("scoop.js.pending.v1")].size, 0)
})

test("typed argument validation runs before sending data", async (t) => {
  const client = await createClient()
  t.after(async () => {
    client.close()
    await client.done
  })
  for (const data of [
    {},
    { value: NaN },
    { value: Infinity },
    { value: "2" },
    { value: 1, scale: "other" },
    { value: 1, x: 0 },
  ])
    await assert.rejects(client.percent(data), TypeError)
  await assert.rejects(client.echo({ message: undefined }), TypeError)
  for (const item of [
    { tag: "Other" },
    { tag: "Valid", values: [] },
    { tag: "Failed", fields: { code: 2 } },
    { tag: "Missing", extra: 0 },
  ])
    await assert.rejects(client.reading({ item }), TypeError)
  await assert.rejects(client.samples({ items: [{ label: "ok", value: 3, extra: true }] }), TypeError)
  await assert.rejects(client.wide({ value: 2n ** 63n }), TypeError)
  await assert.rejects(client.wide({ value: 17 }), TypeError)
  await assert.rejects(client.reverse({ values: Array(3) }), TypeError)
  await assert.rejects(client.reverse({ values: [2147483648] }), TypeError)
  assert.equal(await client.percent({ value: 3, maximum: undefined }), 60)
})

test("failed startup releases the rendezvous and reports termination", async () => {
  await assert.rejects(createClient({ entry: new URL("./missing.mjs", import.meta.url) }), {
    code: "LOAD",
  })
  const session = startSession({ contract: "bad", initial: () => ({}), load: async () => () => 0 })
  await assert.rejects(session.ready, { code: "START" })
  await assert.rejects(session.done, { code: "START" })
  assert.equal(globalThis[Symbol.for("scoop.js.pending.v1")].size, 0)
})

test("source and .slib give equivalent JS signatures; foreign annotations don't opt in", () => {
  const config = projectOptions("examples/scores")
  function read(source) {
    const surface = inspect(config, { source, packageName: "demo.scores" })
    const types = new Values(surface)
    const entries = selectExports(surface)
    const data = entries.map(({ name, method }) => ({
      name,
      type: types.type(method.result, name, true),
      inputs: method.parameters.map((p) => [p.name, p.calling, types.type(p.type, p.name)]),
    }))
    assert.deepEqual(
      entries.map((e) => e.name),
      ["echo", "noop", "percent", "reading", "reverse", "samples", "wide"],
    )
    const [owner] = surface.items
      .flatMap((i) => i.candidates)
      .filter((c) => c.methods?.some((m) => m.id === entries[0].method.id))
    owner.methods.push({ ...entries[0].method, id: "another-overload" })
    assert.throws(() => selectExports(surface), /duplicate JS name/)
    owner.methods.pop()
    const marker = entries[0].method.annotations[0]
    marker.declaringCone = "other:scoop.js:0.1.0"
    assert.ok(!selectExports(surface).some((x) => x.name === "echo"))
    return data
  }
  assert.deepEqual(read(false), read(true))
})
