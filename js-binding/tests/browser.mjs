import { chromium } from "playwright-core"
import { build } from "esbuild"
import { readFile } from "node:fs/promises"
import { existsSync } from "node:fs"
import { resolve } from "node:path"
import { once } from "node:events"
import assert from "node:assert/strict"
import { site } from "../scripts/serve.mjs"

const chrome = process.env.CHROME_PATH ?? "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
const browser = await chromium.launch({
  executablePath: existsSync(chrome) ? chrome : undefined,
  headless: true,
  args: ["--enable-unsafe-swiftshader"],
})
const server = site(resolve("dist")).listen(0, "127.0.0.1")
await once(server, "listening")
const origin = "http://127.0.0.1:" + server.address().port
const page = await browser.newPage({ viewport: { width: 1280, height: 850 } })
const errors = []
page.setDefaultTimeout(15000)
page.on("pageerror", (err) => errors.push(err.message))
page.on("console", (m) => {
  if (m.type() === "error") errors.push(m.text().slice(0, 280))
})
page.on("response", (r) => {
  if (r.status() >= 400) errors.push(r.status() + " " + r.url())
})
await page.route(origin + "/fixture", (route) =>
  route.fulfill({
    contentType: "text/html",
    body: '<!doctype html><link rel="icon" href="data:,"><div id="fixture" style="width:180px;height:38px"></div>',
  }),
)
const canvas = page.locator("canvas")
const count = async (n) =>
  page.waitForFunction((n) => {
    const cs = [...document.querySelectorAll("canvas")]
    return cs.length === n && cs.every((c) => c.style.visibility === "visible")
  }, n)
const starCount = async (n, selector = "canvas") =>
  page.waitForFunction(
    ([n, selector]) => {
      const nodes = [...document.querySelectorAll(selector)]
      return (
        nodes.length &&
        nodes.every((c) => {
          const ctx = c.getContext("2d")
          const val = [12, 39, 66, 93, 120].map((x) => ctx.getImageData(x, 12, 1, 1).data)
          return val[0][3] === 255 && val.filter(([r, g, b]) => r > 240 && b < 80).length === n
        })
      )
    },
    [n, selector],
  )
const pressStar = async (i, n) => canvas.nth(i).click({ position: { x: 12 + 27 * (n - 1), y: 12 } })
try {
  await page.goto(origin + "/site/index.html")
  await count(1)
  await page.waitForFunction(
    () => document.querySelector("canvas").getContext("2d").getImageData(2, 2, 1, 1).data[3] === 255,
  )
  const node = await canvas.elementHandle()
  const rect = await canvas.boundingBox()
  await page.mouse.move(rect.x + rect.width * 0.73, rect.y + rect.height * 0.32)
  await page.mouse.down()
  await page.mouse.move(rect.x + rect.width * 0.43, rect.y + rect.height * 0.57, { steps: 16 })
  await page.mouse.up()
  await page.waitForFunction(() => document.querySelector(".position input").value === "43")
  await page.getByRole("button", { name: "撤销" }).click()
  assert.equal(await page.locator(".position input").first().inputValue(), "73")
  await page.getByRole("button", { name: "重做" }).click()
  assert.equal(await page.locator(".position input").first().inputValue(), "43")
  const x = page.getByRole("spinbutton", { name: "X 坐标" })
  await x.focus()
  await x.pressSequentially("25")
  await x.press("Enter")
  assert.equal(await x.inputValue(), "25")
  await page.locator(".caption input").fill("几何实验")
  await page.getByRole("button", { name: "暮紫" }).click()
  await page.getByRole("button", { name: "回声" }).click()
  await page.getByRole("button", { name: "放大" }).click()
  await page.waitForFunction((w) => document.querySelector("canvas").width > w, rect.width)
  assert.ok(await node.evaluate((c) => c === document.querySelector("canvas")))
  const download = page.waitForEvent("download")
  await page.getByText("导出 PNG").click()
  const image = await readFile(await (await download).path())
  assert.equal(image.readUInt32BE(16), 1200)
  assert.equal(image.readUInt32BE(20), 1500)
  await count(1)
  console.log("React print drag, undo, redo, resize and 1200×1500 export passed")

  await page.getByText("组件实验室").click()
  await count(6)
  await starCount(3, ".binding canvas")
  for (const [i, n] of [5, 4, 2, 1].entries()) {
    await pressStar(i, n)
    await starCount(n, ".binding canvas")
    await page.waitForFunction(
      (n) => document.querySelectorAll("output")[1].textContent === n * 20 + "%",
      n,
    )
    assert.match(
      await page.locator(".log").textContent(),
      new RegExp(["React", "Vue", "Svelte", "DOM"][i]),
    )
  }
  await pressStar(0, 2)
  await page.keyboard.press("ArrowRight")
  await starCount(3, ".binding canvas")
  const b = await canvas.nth(4).boundingBox()
  await page.mouse.move(b.x + b.width * 0.255, b.y + 31)
  await page.mouse.down()
  await page.mouse.move(b.x + b.width * 0.62, b.y + 32, { steps: 20 })
  await page.mouse.up()
  await page.waitForFunction(() => document.querySelector(".log").textContent.includes("onCommit"))
  const [lower, upper] = (await page.locator("output").last().textContent()).split(" – ").map(Number)
  assert.ok(lower >= 60 && lower < 70 && upper === 75)
  await canvas.nth(5).click()
  await starCount(3, ".binding canvas")
  assert.match(await page.locator(".log").textContent(), /onClick/)
  await page.getByText("卸载组件").click()
  await count(0)
  await page.getByText("重新挂载").click()
  await count(6)
  await starCount(3, ".binding canvas")
  console.log("React, Vue, Svelte, plain DOM, standalone service and slider commit passed")

  await page.goto(origin + "/fixture")
  const strict = await build({
    entryPoints: ["tests/strict.jsx"],
    bundle: true,
    write: false,
    format: "esm",
    jsx: "automatic",
    define: { "process.env.NODE_ENV": '"development"' },
  })
  await page.addScriptTag({ type: "module", content: strict.outputFiles[0].text })
  await count(1)
  await starCount(3)
  await pressStar(0, 1)
  await page.waitForFunction(() => window.log.length === 1)
  await starCount(3)
  await pressStar(0, 5)
  await starCount(4)
  assert.deepEqual(await page.evaluate(() => window.log), [1, 5])
  await page.evaluate(() => window.removeWidget())
  await count(0)
  console.log("Development StrictMode, rejected and corrected edits passed")

  await page.goto(origin + "/fixture")
  await page.evaluate(async () => {
    const { mountWidget, Rating } = await import("/widgets/dom/index.mjs")
    const host = document.querySelector("#fixture")
    const obsolete = mountWidget(host, Rating, { inputs: { value: 1 } })
    obsolete.dispose()
    obsolete.dispose()
    await obsolete.done
    host.style.width = "0"
    window.edits = []
    window.problems = []
    window.widget = mountWidget(host, Rating, {
      inputs: { value: 1 },
      onEdit: (change) => edits.push(change),
      onError: (error) => problems.push(error.message),
    })
    widget.commit({ value: 2 })
    widget.commit({ value: 4 })
    host.style.width = "180px"
    await widget.ready
    widget.commit({ value: NaN })
  })
  await starCount(4)
  assert.equal(await page.evaluate(() => window.problems.length), 1)
  await pressStar(0, 2)
  await starCount(2)
  await pressStar(0, 5)
  await starCount(5)
  await page.evaluate(() => widget.commit({ value: 2 }, { through: edits[0].id }))
  await page.waitForTimeout(80)
  await starCount(5)
  await page.evaluate(() => widget.commit({ value: 3 }, { through: edits[1].id }))
  await starCount(3)
  await page.evaluate(() => {
    widget.reset({ value: 4 })
    widget.commit({ value: 1 }, { epoch: 0, through: 2 })
  })
  await starCount(4)
  await page.evaluate(async () => {
    widget.dispose()
    await widget.done
  })
  await count(0)
  console.log("Hidden mount, initial snapshot, validation, late acknowledgement and reset passed")

  await page.evaluate(async () => {
    const { mountWidget, TwoRatings } = await import("/widgets/dom/index.mjs")
    const host = document.querySelector("#fixture")
    host.style.height = "85px"
    window.edits = []
    window.widget = mountWidget(host, TwoRatings, {
      inputs: { first: 1, second: 3 },
      onEdit: (e) => edits.push(e),
    })
    await widget.ready
  })
  await starCount(1)
  await pressStar(0, 2)
  await canvas.click({ position: { x: 94, y: 40 } })
  await page.waitForFunction(() => window.edits.length === 2)
  assert.deepEqual(await page.evaluate(() => edits.map((e) => [e.field, e.value, e.id])), [
    ["first", 2, 1],
    ["second", 4, 2],
  ])
  await page.evaluate(() => widget.commit({ first: 5, second: 3 }, { through: 1 }))
  await starCount(5)
  const second = await canvas.evaluate((c) => c.getContext("2d").getImageData(94, 36, 1, 1).data[0])
  assert.ok(second > 240, "an earlier edit must not replace the second model's draft")
  await page.evaluate(async () => {
    widget.dispose()
    await widget.done
  })
  await count(0)
  console.log("Multiple controlled models keep independent drafts")

  await page.evaluate(async () => {
    const { mountWidget, Rating } = await import("/widgets/dom/index.mjs")
    const host = document.querySelector("#fixture")
    let finish
    const delayed = {
      ...Rating,
      load: () =>
        new Promise((resolve) => {
          finish = resolve
        }),
    }
    const old = mountWidget(host, delayed, { inputs: { value: 1 } })
    old.dispose()
    window.widget = mountWidget(host, Rating, { inputs: { value: 2 } })
    finish(() => {
      throw Error("Disposed mount started")
    })
    await old.done
    await widget.ready
  })
  await count(1)
  await starCount(2)
  await page.evaluate(async () => {
    widget.dispose()
    await widget.done
    const { mountWidget, Rating } = await import("/widgets/dom/index.mjs")
    const host = document.querySelector("#fixture")
    const errors = []
    const bad = mountWidget(
      host,
      {
        ...Rating,
        load: async () => {
          throw Error("missing module")
        },
      },
      {
        inputs: { value: 1 },
        onError: (err) => errors.push(err.code),
      },
    )
    const results = await Promise.allSettled([bad.ready, bad.done])
    if (
      errors.join() !== "LOAD" ||
      results.some((r) => r.status !== "rejected" || r.reason.code !== "LOAD")
    )
      throw Error("Missing startup error")
  })
  await count(0)
  console.log("Delayed startup unmount and module loading failure passed")

  if (process.env.STRESS) {
    await page.evaluate(async () => {
      const { mountWidget, Rating } = await import("/widgets/dom/index.mjs")
      const host = document.querySelector("#fixture")
      for (let pass = 0; pass < 50; pass++) {
        const w = mountWidget(host, Rating, { inputs: { value: 1 } })
        await w.ready
        if (pass === 0)
          for (let i = 0; i < 300; i++) {
            w.commit({ value: 1 + (i % 5) })
            await new Promise(requestAnimationFrame)
          }
        w.dispose()
        await w.done
        if (host.childElementCount || globalThis[Symbol.for("scoop.js.pending.v1")].size)
          throw Error("mount leak")
      }
    })
    console.log("50 mount cycles and 300 animation frames passed")
  }
  if (process.env.BENCH) {
    const bundle = await build({
      entryPoints: ["tests/mounts.jsx"],
      bundle: true,
      write: false,
      format: "esm",
      jsx: "automatic",
      minify: true,
    })
    const timings = []
    for (const n of [1, 4, 16])
      for (const kind of ["DOM", "React"]) {
        await page.goto(origin + "/fixture")
        await page.addScriptTag({ type: "module", content: bundle.outputFiles[0].text })
        await page.waitForFunction(() => !!window.measureMounts)
        timings.push(await page.evaluate(([kind, n]) => window.measureMounts(kind, n), [kind, n]))
      }
    console.table(timings)
  }
  assert.deepEqual(errors, [])
} finally {
  if (errors.length) console.error(errors)
  await browser.close()
  server.close()
}
