import { mountWidget, OrbitPrint } from "../dist/widgets/dom/index.mjs"

// Render at print resolution with the same Scoop factory, independent of the zoomed preview.
export async function savePrint(inputs) {
  const host = document.createElement("div")
  Object.assign(host.style, {
    position: "fixed",
    left: "-5000px",
    top: "0",
    width: 1200 / devicePixelRatio + "px",
    height: 1500 / devicePixelRatio + "px",
    pointerEvents: "none",
  })
  document.body.append(host)
  let widget
  try {
    widget = mountWidget(host, OrbitPrint, { inputs })
    await widget.ready
    const canvas = host.querySelector("canvas")
    const ctx = canvas.getContext("2d")
    for (let i = 0; i < 120; i++) {
      await new Promise(requestAnimationFrame)
      if (!ctx.getImageData(0, 0, 1, 1).data[3]) continue
      const blob = await new Promise((resolve) => canvas.toBlob(resolve, "image/png"))
      if (!blob) break
      const link = document.createElement("a")
      link.download = "Orbit-Press-" + inputs.edition + ".png"
      link.href = URL.createObjectURL(blob)
      link.click()
      setTimeout(() => URL.revokeObjectURL(link.href), 4000)
      return
    }
    throw Error("无法生成海报")
  } finally {
    widget?.dispose()
    host.remove()
  }
}
