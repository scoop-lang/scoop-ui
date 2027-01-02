// Run against a local build or the published Gallery.
import assert from "node:assert/strict";
import { createRequire } from "node:module";

const { chromium } = createRequire(import.meta.url)("playwright-core");
const url = process.argv[2] || "http://127.0.0.1:8000/";
const browser = await chromium.launch({ channel: process.env.CHROMIUM_CHANNEL || "chrome" });

try {
  const page = await browser.newPage({ viewport: { width: 1120, height: 900 } });
  const errors = [];
  page.on("pageerror", error => errors.push(error.message));
  page.on("console", event => {
    if (event.type() === "error") errors.push(event.text());
  });
  // Capture the exact text passed to the browser without touching the system clipboard.
  await page.addInitScript(() => {
    navigator.clipboard.writeText = async text => { window.copiedCode = text; };
  });
  const font = page.waitForResponse(response =>
    new URL(response.url()).pathname.endsWith("/Gallery-DejaVuSansMono.ttf"), { timeout: 90000 });
  await page.goto(url, { timeout: 90000 });
  assert((await font).ok());
  const control = (name, role = "button") => page.getByRole(role, { name, exact: true });
  const press = async (name, role) => {
    await control(name, role).evaluate(element => element.click());
  };
  const has = text => page.waitForFunction(value =>
    Array.from(document.querySelectorAll("[role]")).some(element =>
      (element.getAttribute("aria-label") || element.innerText).includes(value)), text,
    { timeout: 10000 });

  await control("Conversation app").waitFor({ timeout: 90000 });
  await press("Conversation app");
  await has("review.scoop");
  await has("editor.readOnly = true");
  const copy = await control("Copy").boundingBox();
  assert(copy);
  await page.mouse.click(copy.x + copy.width / 2, copy.y + copy.height / 2);
  await page.waitForFunction(() => typeof window.copiedCode === "string");
  assert.equal(await page.evaluate(() => window.copiedCode),
    "val editor = CodeEditorState(document)\neditor.readOnly = true");
  await has("Read project.scoop");
  await press("Reviewed 2 files");
  await page.locator('[aria-label="Read project.scoop"]').waitFor({ state: "hidden" });
  await press("Reviewed 2 files");
  await has("Read review.md");
  await press("Answer questions");
  await press("Development", "radio");
  await press("Save answers");
  await press("Restore answers");
  await has("Draft restored as the reset baseline");
  const geometry = new Set();
  for (const style of ["Fluent", "macOS", "Material", "Liquid Glass", "shadcn"]) {
    await press("Style");
    await press(style, "menuitem");
    await control(style, "menuitem").waitFor({ state: "hidden" });
    await press("Answer questions");
    const choice = control("Development", "radio");
    assert.equal(await choice.getAttribute("aria-checked"), "true", style);
    assert.equal(await control("Research (coming soon)", "radio").getAttribute("aria-disabled"), "true", style);
    const [first, second, next, toolbar, save, composer, send] = await Promise.all([
      choice, control("Design", "radio"), control("Next"), control("Older messages"),
      control("Save answers"), control("Write a message", "textbox"), control("Send")
    ].map(item => item.boundingBox()));
    const near = (a, b, tolerance = 0.5) =>
      assert(Math.abs(a - b) <= tolerance, style + " expected " + a + " to align with " + b);
    near(first.x, second.x);
    near(first.height, second.height);
    near(first.x + first.width, next.x + next.width);
    near(toolbar.x, save.x);
    // The textbox occupies the space inside the composer's themed border.
    near(toolbar.x, composer.x, 1.5);
    near(send.width, send.height);
    // At the standard demo width the restored draft status should fit inside the scroller.
    await page.waitForFunction(() => {
      const status = [...document.querySelectorAll('[role="paragraph"]')]
        .find(p => p.innerText.startsWith("Draft restored"));
      const viewport = status?.closest('[role="list"]')?.getBoundingClientRect();
      return viewport && status.getBoundingClientRect().bottom <= viewport.bottom + 0.5;
    }, undefined, { timeout: 5000 });
    geometry.add([first.x - save.x, first.height, next.height].join("/"));
  }
  assert(geometry.size > 1, "Switching themes should change the measured layout");
  await press("Design", "radio");
  await press("Next");
  await press("Search documents", "checkbox");
  await press("Next");
  await press("Skip");
  await press("Submit");
  await has("Submitted 3 answers");

  const box = await control("Write a message", "textbox").boundingBox();
  assert(box);
  await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2);
  await page.keyboard.insertText("你好 Scoop");
  await press("Send");
  await has("你好 Scoop");
  await has("Reply complete");
  assert.deepEqual(errors, []);
  console.log("PASS Conversation font, Markdown, trace, five themes, questionnaire and streaming reply");
} finally {
  await browser.close();
}
