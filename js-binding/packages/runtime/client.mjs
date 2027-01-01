import { startSession } from "./session.mjs"
import { convert, encodeInputs } from "./value.mjs"

export async function client(schema, load) {
  const session = startSession({ contract: schema.contract, initial: () => ({}), load })
  await session.ready
  const api = { close: session.close, done: session.done }
  for (const method of schema.methods) {
    api[method.name] = async (args = {}) => {
      const result = await session.call(method.name, encodeInputs(method, args))
      return convert(method.result, result, method.name + " return value", true)
    }
  }
  return Object.freeze(api)
}
