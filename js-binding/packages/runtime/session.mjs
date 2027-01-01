// One short-lived rendezvous per start, shared across ESM copies in this realm.
const key = Symbol.for("scoop.js.pending.v1")
const pending = (globalThis[key] ??= new Map())

export class BridgeError extends Error {
  constructor(code, message, details = {}) {
    super(message)
    this.name = "BridgeError"
    this.code = code
    Object.assign(this, details)
  }
}

export function deferred() {
  let resolve, reject
  const promise = new Promise((ok, fail) => {
    resolve = ok
    reject = fail
  })
  promise.catch(() => {}) // Observing ready/done is optional for hosts with error listeners.
  return { promise, resolve, reject }
}

// The native callback copies bytes synchronously. Dispatch user JS on a clean stack.
export function startSession({ load, contract, initial, options, onEvent, onError }) {
  const token = crypto.randomUUID()
  const ready = deferred(),
    done = deferred()
  let app,
    send,
    closed = false,
    next = 0,
    failure
  const requests = new Map()
  const closedError = new BridgeError("CLOSED", "Scoop session closed")
  function close(error) {
    if (closed) return
    closed = true
    failure = error
    pending.delete(token)
    send = undefined
    ready.reject(error ?? closedError)
    for (const request of requests.values()) request.reject(error ?? closedError)
    requests.clear()
    app?.close()
    if (error) onError?.(error)
  }
  function receive(data) {
    if (closed) return
    let message
    try {
      message = JSON.parse(data)
    } catch {
      close(new BridgeError("PROTOCOL", "Malformed bridge message"))
      return
    }
    if (!message || typeof message !== "object" || Array.isArray(message)) {
      close(new BridgeError("PROTOCOL", "Invalid response"))
      return
    }
    if ("event" in message) {
      try {
        onEvent?.(message.event, message.data)
      } catch (error) {
        onError?.(error)
      }
      return
    }
    const req = requests.get(message.id)
    if (!req) return close(new BridgeError("PROTOCOL", "Unrecognized response"))
    requests.delete(message.id)
    if ("error" in message) {
      req.reject(new BridgeError("SCOOP", message.error, { op: req.op, id: message.id }))
    } else req.resolve(message.result)
  }
  function checkReady() {
    if (app && send && !closed) ready.resolve()
  }
  const port = {
    initial: () => JSON.stringify({ protocol: 1, contract, initial: initial() }),
    listen: (callback) => {
      if (!closed) {
        send = callback
        checkReady()
      }
    },
    receive: (data) => queueMicrotask(() => receive(data)),
  }
  async function boot() {
    try {
      let run
      try {
        run = await load()
      } catch (cause) {
        throw new BridgeError("LOAD", "Cannot load Scoop module: " + cause.message, { cause })
      }
      if (closed) return
      pending.set(token, port)
      let diagnostic = ""
      const result = await run({
        ...options,
        argv: [token],
        write: (fd, bytes) => {
          const text = new TextDecoder().decode(bytes)
          if (fd === 2) diagnostic = (diagnostic + text).slice(-2048)
          if (!closed) (fd === 2 ? console.error : console.log)(text)
        },
      })
      if (!result || typeof result === "number" || typeof result.close !== "function" || !result.done)
        throw new BridgeError("START", diagnostic || "Scoop exited during startup (" + result + ")")
      app = result
      if (!closed && !send) {
        close(new BridgeError("PROTOCOL", "Scoop module did not register the expected bridge"))
      } else if (closed) app.close()
      else checkReady()
      const code = await app.done
      if (!closed) close(new BridgeError("EXIT", "Unexpected Scoop exit (" + code + ")"))
    } catch (error) {
      if (!closed) close(error)
      else if (app) failure ??= error
    } finally {
      pending.delete(token)
      if (failure) done.reject(failure)
      else done.resolve()
    }
  }
  void boot()
  async function call(op, args) {
    if (closed) throw closedError
    const id = ++next
    const data = JSON.stringify({ id, op, args })
    await ready.promise
    if (closed) throw failure ?? closedError
    return new Promise((resolve, reject) => {
      requests.set(id, { op, resolve, reject })
      // Promise continuations are FIFO. No calls from inside the callback stack.
      try {
        send(data)
      } catch (error) {
        close(error)
      }
    })
  }
  return { ready: ready.promise, done: done.promise, close: () => close(), call }
}
