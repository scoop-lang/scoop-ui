import { StrictMode, useState } from "react"
import { createRoot } from "react-dom/client"
import { Rating } from "../dist/widgets/react/index.mjs"

const root = createRoot(document.getElementById("fixture"))
function Controlled() {
  const [value, change] = useState(3)
  return (
    <Rating
      value={value}
      style={{ width: 170, height: 40 }}
      entry={new URL("/widgets/widgets.web/app.mjs", location.href)}
      onChange={(n) => {
        window.log.push(n)
        if (n !== 1) change(Math.min(4, n))
      }}
    />
  )
}
window.log = []
root.render(
  <StrictMode>
    <Controlled />
  </StrictMode>,
)
window.removeWidget = () => root.unmount()
