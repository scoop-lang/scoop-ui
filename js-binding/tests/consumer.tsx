import {
  Rating,
  RangeSlider,
  TwoRatings,
  ActionButton,
  OrbitPrint,
} from "../dist/widgets/react/index.mjs"
import * as DOM from "../dist/widgets/dom/index.mjs"
import { createClient } from "../dist/scores/index.mjs"

const controlled = <Rating value={3} enabled={false} onChange={(v) => v.toFixed(1)} />
const multi = (
  <TwoRatings
    first={1}
    second={4}
    onFirstChange={(n) => n.toFixed()}
    onSecondChange={(n) => n.toFixed()}
  />
)
const range = (
  <RangeSlider
    value={[5, 10]}
    onChange={(vs) => vs.map((v) => v.toFixed())}
    onCommit={(vs) => vs.length}
  />
)
const action = <ActionButton text="Go" onClick={() => {}} />
// @ts-expect-error a controlled widget requires a change handler
const missing = <Rating value={2} />
// @ts-expect-error string is not a score
const invalid = <Rating value="4" onChange={() => {}} />
// @ts-expect-error non-data framework properties must not reach plain JS
DOM.mountWidget(document.body, DOM.Rating, { inputs: { value: 2, className: "bad" } })
DOM.mountWidget(document.body, DOM.Rating, { inputs: { value: 3 }, onEdit: (e) => e.value.toFixed() })
async function useClient() {
  const api = await createClient()
  const n: number = await api.percent({ value: 4, scale: "Linear" })
  await api.samples({ items: [{ label: "test", value: 3 }] })
  const item = await api.reading({ item: { tag: "Missing" } })
  if (item.tag === "Valid") item.values[0].label.toUpperCase()
  // @ts-expect-error missing required variant payload
  await api.reading({ item: { tag: "Failed" } })
  // @ts-expect-error unexported method
  await api.helper()
  api.close()
  await api.done
  return n
}
