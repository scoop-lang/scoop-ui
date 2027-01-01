// Exercise the canvas pointer path, including the frame that retires the menu.
import assert from "node:assert/strict";
import { createRequire } from "node:module";

const { chromium } = createRequire(import.meta.url)("playwright-core");
const url = process.argv[2] || "http://127.0.0.1:8000/";
const browser = await chromium.launch({ channel: process.env.CHROMIUM_CHANNEL || "chrome" });

try {
  const page = await browser.newPage({ viewport: { width: 1280, height: 720 } });
  const errors = [];
  page.on("pageerror", error => errors.push(error.message));
  page.on("console", event => {
    if (event.type() === "error") errors.push(event.text());
  });
  await page.goto(url, { timeout: 90000 });
  const status = page.locator("output");
  const example = page.getByRole("button", { name: "Settings cells", exact: true });
  await example.waitFor({ timeout: 90000 });
  // The example can be outside the sidebar's scroll viewport.
  await example.evaluate(element => element.click());
  const selectors = page.getByRole("button", { name: "Stream quality", exact: true });

  async function click(control) {
    await control.waitFor({ timeout: 5000 });
    const box = await control.boundingBox();
    assert(box);
    await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2);
  }

  for (const [index, choice] of [[0, "Low"], [0, "Standard"], [1, "High"], [0, "Low"]]) {
    await click(selectors.nth(index));
    const item = page.getByRole("menuitem", { name: choice, exact: true });
    await click(item);
    await item.waitFor({ state: "hidden", timeout: 5000 });
    assert.doesNotMatch(await status.innerText(), /stopped/i);
    assert.equal(await selectors.count(), 2);
    for (const control of await selectors.all()) {
      assert.equal(await control.getAttribute("aria-expanded"), "false");
      assert.equal(await control.getAttribute("aria-valuetext"), choice);
    }
    assert.equal(await selectors.first().getAttribute("aria-description"), "Applies to the next track.");
  }
  assert.deepEqual(errors, []);
  console.log("PASS Settings cells selection, popup dismissal and accessible values");
} finally {
  await browser.close();
}
