import { createRef } from "react"
import { flushSync } from "react-dom"
import { createRoot } from "react-dom/client"
import { Rating } from "../dist/widgets/react/index.mjs"
import * as DOM from "../dist/widgets/dom/index.mjs"

const entry = new URL("/widgets/widgets.web/app.mjs", location.href)
const tick = () => new Promise(requestAnimationFrame)

function mountReact(host, refs) {
  const root = createRoot(host)
  function render(value) {
    flushSync(() =>
      root.render(
        refs.map((ref, id) => (
          <Rating
            key={id}
            value={value}
            ref={ref}
            onChange={() => {}}
            entry={entry}
            style={{ width: 170, height: 36 }}
          />
        )),
      ),
    )
  }
  render(1)
  return { render, close: () => root.unmount() }
}
function mountDOM(host, refs) {
  for (const ref of refs) {
    const box = document.createElement("div")
    box.style.cssText = "width:170px;height:36px"
    host.append(box)
    ref.current = DOM.mountWidget(box, DOM.Rating, { inputs: { value: 1 }, entry })
  }
  return {
    render(value) {
      for (const ref of refs) ref.current.commit({ value })
    },
    async close() {
      for (const ref of refs) ref.current.dispose()
      await Promise.all(refs.map((ref) => ref.current.done))
      host.replaceChildren()
    },
  }
}

// The result includes waiting for the browser's next animation frame and the pixel read.
window.measureMounts = async (kind, n) => {
  const refs = Array.from({ length: n }, () => createRef())
  const host = document.querySelector("#fixture")
  const start = performance.now()
  const group = (kind === "React" ? mountReact : mountDOM)(host, refs)
  try {
    await Promise.all(refs.map((ref) => ref.current.ready))
    const ready = performance.now() - start
    const contexts = Array.from(host.querySelectorAll("canvas"), (c) => c.getContext("2d"))
    if (contexts.length !== n) throw Error("Wrong canvas count")
    async function painted(five) {
      for (let i = 0; i < 120; i++) {
        await tick()
        if (
          contexts.every((ctx) => {
            const [r, , b, a] = ctx.getImageData(120, 12, 1, 1).data
            return a === 255 && (r > 240 && b < 80) === five
          })
        )
          return performance.now()
      }
      throw Error("Timed out waiting for all rating canvases to update")
    }
    const first = (await painted(false)) - start
    const latency = []
    for (let i = 0; i < 30; i++) {
      const five = i % 2 === 0
      const before = performance.now()
      group.render(five ? 5 : 1)
      latency.push((await painted(five)) - before)
    }
    latency.sort((a, b) => a - b)
    return {
      kind,
      n,
      readyMs: Math.round(ready),
      firstFrameMs: Math.round(first),
      updateP50Ms: +latency[14].toFixed(1),
      updateP95Ms: +latency[28].toFixed(1),
    }
  } finally {
    await group.close()
    if (host.querySelector("canvas")) throw Error("Canvas remained after teardown")
  }
}
