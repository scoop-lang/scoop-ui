import { startSession, deferred, BridgeError } from "./session.mjs"
import { encodeInputs, convert } from "./value.mjs"

const hosts = new WeakMap()

/** A mount owns exactly one canvas. Only committed, validated values reach Scoop. */
export function mountWidget(host, definition, options) {
  if (hosts.has(host)) throw new Error("This host already has a widget")
  const { spec, contract, load } = definition
  const initial = encodeInputs(spec, options.inputs)
  const ready = deferred(),
    done = deferred()
  const canvas = host.ownerDocument.createElement("canvas")
  canvas.style.cssText = "display:block;width:100%;height:100%;border:0;padding:0;visibility:hidden"
  host.append(canvas)
  hosts.set(host, canvas)
  let latest = { name: spec.name, inputs: initial, revision: 1, epoch: 0, through: 0 }
  let listeners = options
  let highestEdit = 0,
    sent = 0,
    disposed = false,
    observer,
    session,
    scheduled = false,
    active = false

  function report(error) {
    if (!disposed) (listeners.onError ?? console.error)(error)
  }
  function event(name, data) {
    if (disposed || data.epoch !== latest.epoch) return
    if (name === "ui.edit") {
      const input = spec.inputs.find((p) => p.name === data.field)
      const value = convert(input.type, data.value, data.field, true)
      highestEdit = data.id
      listeners.onEdit?.({ ...data, value })
    } else if (name === "ui.event") {
      const e = spec.events.find((e) => e.name === data.name)
      const args = e.args.map((t, i) => convert(t, data.args[i], data.name, true))
      listeners.onEvent?.({ name: e.name, args })
    }
  }
  function flush() {
    scheduled = false
    if (!active || disposed || sent === latest.revision) return
    sent = latest.revision
    session.call("ui.commit", latest).catch(report)
  }
  function commit(values, { through = latest.through, epoch = latest.epoch } = {}, reset = false) {
    if (disposed || (!reset && (epoch !== latest.epoch || through < latest.through))) return
    let inputs
    try {
      if (!Number.isSafeInteger(through) || through < 0 || through > highestEdit)
        throw RangeError("Invalid acknowledgement")
      inputs = encodeInputs(spec, values)
    } catch (error) {
      report(error)
      return
    }
    if (!reset && through === latest.through && JSON.stringify(inputs) === JSON.stringify(latest.inputs))
      return
    latest = {
      name: spec.name,
      inputs,
      revision: latest.revision + 1,
      through: reset ? 0 : through,
      epoch: reset ? latest.epoch + 1 : epoch,
    }
    if (!scheduled) {
      scheduled = true
      queueMicrotask(flush)
    }
  }
  function detach() {
    disposed = true
    observer?.disconnect()
    listeners = {}
    if (hosts.get(host) === canvas) {
      hosts.delete(host)
      canvas.remove()
    }
  }
  function start() {
    if (session || disposed || !canvas.clientWidth || !canvas.clientHeight) return
    observer?.disconnect()
    session = startSession({
      contract,
      load: () => load(options.entry),
      options: { canvas, renderer: options.renderer ?? "raster" },
      initial: () => {
        sent = latest.revision
        return latest
      },
      onEvent: event,
      onError: report,
    })
    session.ready.then(() => {
      if (disposed) return
      active = true
      flush()
      canvas.style.visibility = "visible"
      ready.resolve()
    }, ready.reject)
    session.done.then(
      () => {
        detach()
        done.resolve()
      },
      (err) => {
        detach()
        done.reject(err)
      },
    )
  }
  observer = new ResizeObserver(start)
  observer.observe(canvas)
  start()
  return {
    ready: ready.promise,
    done: done.promise,
    commit: (inputs, ack) => commit(inputs, ack),
    reset: (inputs) => commit(inputs, {}, true),
    setListeners: (next) => {
      if (!disposed) listeners = next
    },
    focus: () => {
      if (!disposed) canvas.focus()
    },
    dispose() {
      if (disposed) return
      disposed = true
      ready.reject(new BridgeError("CLOSED", "Widget unmounted"))
      session?.close()
      detach()
      if (!session) done.resolve()
    },
  }
}
