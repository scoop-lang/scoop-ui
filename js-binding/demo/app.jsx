import { StrictMode, useEffect, useLayoutEffect, useRef, useState } from "react"
import { createRoot } from "react-dom/client"
import {
  Undo2,
  Redo2,
  RotateCcw,
  Shuffle,
  Download,
  Plus,
  Minus,
  Maximize,
  Move,
  Check,
  ArrowUpRight,
  Code2,
  PanelsTopLeft,
  Loader,
  ArrowLeftRight,
  X,
} from "lucide-react"
import { OrbitPrint, RangeSlider, ActionButton, Rating } from "../dist/widgets/react/index.mjs"
import { createClient } from "../dist/scores/index.mjs"
import { savePrint } from "./export.mjs"
import "./style.css"

const inks = [
  ["群青", 0x2625c9, 0xfff8e8, 0xff5428],
  ["松绿", 0x005442, 0xf5f3d5, 0xfeb940],
  ["朱红", 0xe13b25, 0xffefdb, 0x29243c],
  ["暮紫", 0x502880, 0xf7dbef, 0xf47448],
  ["夜幕", 0xf3e7be, 0x171c31, 0xbaff51],
]
const presets = [
  ["轨道", "Orbit", 25, 32, 60, 0],
  ["回声", "Echo", 33, -10, 58, 1],
  ["折页", "Fold", 23, -21, 80, 2],
]
const base = { motif: 0, title: "Orbit", count: 25, angle: 32, spread: 60, palette: 0, value: [73, 32] }
const cssColor = (n) => "#" + n.toString(16).padStart(6, "0")
const clamp = (n, min, max) => Math.min(max, Math.max(min, n))
const random = (low, high) => Math.floor(low + Math.random() * (high - low + 1))
const printProps = (art) => {
  const { palette, ...rest } = art
  const [, ink, paper, accent] = inks[palette]
  return { ...rest, ink, paper, accent, edition: String(art.motif + 1).padStart(3, "0") }
}
function Glyph({ kind }) {
  return (
    <svg width="60" height="44" viewBox="-36 -28 72 56" aria-hidden>
      {Array.from({ length: kind === 1 ? 16 : 10 }, (_, i) => {
        const y = (i - 4.5) * 4.15
        if (kind === 1)
          return (
            <ellipse
              key={i}
              rx="25"
              ry="9"
              fill="none"
              stroke="currentColor"
              transform={`rotate(${i * 11.25})`}
            />
          )
        const transform = `rotate(${kind === 0 ? 32 : -22}) translate(0 ${y}) rotate(${kind === 0 ? y * 1.3 : 16 * Math.sin(i * 0.7)})`
        return kind === 0 ? (
          <ellipse
            key={i}
            rx="20"
            ry="7"
            fill="currentColor"
            stroke="var(--tile)"
            transform={transform}
          />
        ) : (
          <rect key={i} x="-20" y="-2" width="40" height="3" fill="currentColor" transform={transform} />
        )
      })}
    </svg>
  )
}
function Knob({ name, field, value, min, max, unit = "", onInput, start }) {
  return (
    <label className="knob">
      <span>{name}</span>
      <output>
        {value}
        {unit}
      </output>
      <input
        type="range"
        aria-label={name}
        min={min}
        max={max}
        value={value}
        style={{ "--at": ((value - min) / (max - min)) * 100 + "%" }}
        onPointerDown={start}
        onKeyDown={(e) => {
          if (!e.repeat && e.key !== "Tab") start()
        }}
        onChange={(e) => onInput({ [field]: Number(e.target.value) })}
      />
    </label>
  )
}
function Coordinate({ axis, value, record, onChange }) {
  const [draft, setDraft] = useState(null)
  return (
    <label>
      {axis}
      <input
        type="number"
        min="8"
        max="92"
        aria-label={axis + " 坐标"}
        value={draft ?? Math.round(value)}
        onFocus={(e) => e.target.select()}
        onChange={(e) => {
          if (draft === null) record()
          const raw = e.target.value
          setDraft(raw)
          if (raw !== "" && Number(raw) >= 8 && Number(raw) <= 92) onChange(Number(raw))
        }}
        onKeyDown={(e) => {
          if (e.key === "Enter") e.currentTarget.blur()
        }}
        onBlur={() => {
          if (draft !== null && draft !== "") onChange(clamp(Number(draft), 8, 92))
          setDraft(null)
        }}
      />
      %
    </label>
  )
}

function Panel({ art, patch, record, change, reset }) {
  function choose(motif) {
    const [, title, count, angle, spread, palette] = presets[motif]
    change({ ...base, motif, title, count, angle, spread, palette })
  }
  return (
    <aside className="panel">
      <div className="line panelHead">
        <h2>
          设计参数 <span>React</span>
        </h2>
        <button onClick={reset} className="muted">
          <RotateCcw />
          重置
        </button>
      </div>
      <section>
        <h3>图形样式</h3>
        <div className="motifs">
          {presets.map(([label], i) => (
            <button key={i} aria-pressed={art.motif === i} onClick={() => choose(i)}>
              <Glyph kind={i} />
              {label}
            </button>
          ))}
        </div>
      </section>
      <section className="palette">
        <div className="line">
          <h3>印刷配色</h3>
          <span>{inks[art.palette][0]}</span>
        </div>
        <div>
          {inks.map(([name, a, b, c], i) => (
            <button
              key={name}
              aria-label={name}
              title={name}
              aria-pressed={i === art.palette}
              style={{ "--ink": cssColor(a), "--paper": cssColor(b), "--accent": cssColor(c) }}
              onClick={() => change({ palette: i })}
            >
              <i>{i === art.palette && <Check />}</i>
            </button>
          ))}
        </div>
      </section>
      <section className="params">
        <Knob
          name="重复次数"
          field="count"
          min={6}
          max={46}
          value={art.count}
          start={record}
          onInput={patch}
        />
        <Knob
          name="旋转角度"
          field="angle"
          min={-90}
          max={90}
          value={art.angle}
          unit="°"
          start={record}
          onInput={patch}
        />
        <Knob
          name="展开幅度"
          field="spread"
          min={0}
          max={100}
          value={art.spread}
          unit="%"
          start={record}
          onInput={patch}
        />
      </section>
      <section className="caption">
        <label>
          <h3>海报标题</h3>
          <input
            type="text"
            maxLength={14}
            value={art.title}
            onFocus={record}
            placeholder="输入标题"
            onChange={(e) => patch({ title: e.target.value })}
          />
        </label>
      </section>
      <div className="position">
        <div className="line">
          <h3>圆点位置</h3>
          <span className="info">
            <ArrowLeftRight />
            双向绑定
          </span>
        </div>
        <div>
          {["X", "Y"].map((axis, i) => (
            <Coordinate
              key={axis}
              axis={axis}
              value={art.value[i]}
              record={record}
              onChange={(next) => patch({ value: art.value.map((v, j) => (j === i ? next : v)) })}
            />
          ))}
        </div>
      </div>
    </aside>
  )
}

function Preview({ art, patch, record, undo, redo, canUndo, canRedo, report }) {
  const [zoom, setZoom] = useState(100)
  const [available, setAvailable] = useState(0)
  const [loaded, setLoaded] = useState(false)
  const viewport = useRef(),
    widget = useRef()
  const dragging = useRef(false)
  useLayoutEffect(() => {
    const node = viewport.current
    const resize = () =>
      setAvailable(Math.floor(Math.min(node.clientWidth - 48, (node.clientHeight - 40) * 0.8)))
    resize()
    const watch = new ResizeObserver(resize)
    watch.observe(node)
    return () => watch.disconnect()
  }, [])
  useEffect(() => {
    let live = true
    widget.current.ready?.then(
      () => {
        if (live) setLoaded(true)
      },
      () => {},
    )
    return () => {
      live = false
    }
  }, [])
  function move(value) {
    if (!dragging.current) {
      record()
      dragging.current = true
    }
    patch({ value })
  }
  return (
    <main className="stage">
      <div className="line stageTop">
        <div className="tags">
          <i />
          Scoop UI<span>Canvas</span>
        </div>
        <div className="toolset">
          <button disabled={!canUndo} aria-label="撤销" title="撤销" onClick={undo}>
            <Undo2 />
          </button>
          <button disabled={!canRedo} aria-label="重做" title="重做" onClick={redo}>
            <Redo2 />
          </button>
        </div>
      </div>
      <div ref={viewport} className="viewport">
        <div
          className="sheet"
          style={{ width: (available * zoom) / 100, background: cssColor(inks[art.palette][2]) }}
        >
          {!loaded && <Loader className="working" />}
          <OrbitPrint
            {...printProps(art)}
            className="canvas"
            ref={widget}
            onChange={move}
            onCommit={() => {
              dragging.current = false
            }}
            onError={report}
            hostProps={{
              "aria-label": "可交互海报",
              onPointerCancel: () => {
                dragging.current = false
              },
            }}
          />
        </div>
      </div>
      <div className="line stageBottom">
        <span>
          <Move />
          拖动海报移动圆点
        </span>
        <div className="toolset">
          <button aria-label="缩小" disabled={zoom <= 50} onClick={() => setZoom(zoom - 10)}>
            <Minus />
          </button>
          <output>{zoom}%</output>
          <button aria-label="放大" disabled={zoom >= 160} onClick={() => setZoom(zoom + 10)}>
            <Plus />
          </button>
          <button title="适应窗口" aria-label="适应窗口" onClick={() => setZoom(100)}>
            <Maximize />
          </button>
        </div>
      </div>
    </main>
  )
}
function AdapterRating({ kind, value, change, onError }) {
  const host = useRef(),
    adapter = useRef(),
    current = useRef()
  useLayoutEffect(() => {
    current.current = { value, change }
    adapter.current?.set(value)
  })
  useEffect(() => {
    let active = true
    import(new URL(kind + ".js", import.meta.url))
      .then((m) => {
        if (active)
          adapter.current = m.attach(
            host.current,
            current.current.value,
            (v) => current.current.change(v),
            onError,
          )
      })
      .catch(onError)
    return () => {
      active = false
      adapter.current?.close()
      adapter.current = null
    }
  }, [kind])
  return <div className="adapter" ref={host} />
}

function Lab({ report }) {
  const [score, setScore] = useState(3),
    [range, setRange] = useState([25, 75])
  const [percent, setPercent] = useState(),
    [last, setLast] = useState("等待操作")
  const [enabled, setEnabled] = useState(true)
  const client = useRef()
  useEffect(() => {
    client.current = createClient({ entry: new URL("../service.web/app.mjs", import.meta.url) })
    const conn = client.current
    return () => {
      conn.then(
        (c) => c.close(),
        () => {},
      )
    }
  }, [])
  useEffect(() => {
    let live = true
    client.current
      .then((c) => c.percent({ value: score }))
      .then((n) => {
        if (live) setPercent(n)
      })
      .catch((e) => {
        if (live) report(e)
      })
    return () => {
      live = false
    }
  }, [score])
  const edit = (source, value) => {
    setScore(value)
    setLast(source + " → " + value + " / 5")
  }
  return (
    <main className="lab">
      <div>
        <div className="line">
          <h1>组件实验室</h1>
          <button className="secondary" onClick={() => setEnabled(!enabled)}>
            {enabled ? "卸载组件" : "重新挂载"}
          </button>
        </div>
        <p>点击任意一行的星星，四个独立的 Scoop UI 画布将同步更新。</p>
        <div className="labGrid">
          <article>
            <div className="line">
              <h2>同一组件，四种宿主</h2>
              <output>{score} / 5</output>
            </div>
            {["React", "Vue", "Svelte", "DOM"].map((label) => (
              <div className="binding" key={label}>
                <div>
                  <h3>{label}</h3>
                  <code>
                    {
                      {
                        React: "value + onChange",
                        Vue: "v-model",
                        Svelte: "bind:value",
                        DOM: "mountWidget",
                      }[label]
                    }
                  </code>
                </div>
                {enabled ? (
                  label === "React" ? (
                    <Rating
                      className="rating"
                      value={score}
                      onChange={(value) => edit(label, value)}
                      onError={report}
                    />
                  ) : (
                    <AdapterRating
                      kind={label.toLowerCase()}
                      value={score}
                      change={(value) => edit(label, value)}
                      onError={report}
                    />
                  )
                ) : (
                  <small>已卸载</small>
                )}
              </div>
            ))}
          </article>
          <div>
            <article>
              <div className="line">
                <h2>通用 JS 接口</h2>
                <output>{percent ?? "…"}%</output>
              </div>
              <p>计算由没有画布的 Scoop 实例完成。</p>
              <code>await scores.percent({"{ value: " + score + " }"})</code>
            </article>
            <article>
              <div className="line">
                <h2>范围滑块</h2>
                <output>{range.join(" – ")}</output>
              </div>
              {enabled && (
                <>
                  <RangeSlider
                    value={range}
                    onChange={setRange}
                    onCommit={(v) => setLast("onCommit → [" + v.join(", ") + "]")}
                    onError={report}
                    style={{ height: 64 }}
                  />
                  <ActionButton
                    text="Reset"
                    style={{ height: 46 }}
                    onError={report}
                    onClick={() => {
                      setRange([25, 75])
                      setScore(3)
                      setLast("onClick → Reset")
                    }}
                  />
                </>
              )}
            </article>
          </div>
        </div>
        <div className="log">
          <i />
          最近事件 <code>{last}</code>
        </div>
      </div>
    </main>
  )
}

function App() {
  const [lab, setLab] = useState(location.hash === "#lab")
  const [art, setArt] = useState(base),
    [history, updateHistory] = useState({ previous: [], next: [] })
  const [saving, setSaving] = useState(false),
    [error, setError] = useState("")
  const report = (err) => {
    console.error(err)
    setError(err.message || String(err))
  }
  function record() {
    updateHistory((h) => ({ previous: [...h.previous.slice(-39), art], next: [] }))
  }
  function patch(change) {
    setArt((old) => ({ ...old, ...change }))
  }
  function change(data) {
    record()
    patch(data)
  }
  function undo() {
    const { previous, next } = history
    if (previous.length) {
      updateHistory({ previous: previous.slice(0, -1), next: [...next, art] })
      setArt(previous.at(-1))
    }
  }
  function redo() {
    const { previous, next } = history
    if (next.length) {
      updateHistory({ previous: [...previous, art], next: next.slice(0, -1) })
      setArt(next.at(-1))
    }
  }
  function shuffle() {
    const motif = random(0, 2)
    change({
      motif,
      title: presets[motif][1],
      count: random(10, 42),
      spread: random(12, 96),
      angle: random(-70, 70),
      palette: random(0, 4),
      value: [random(22, 80), random(25, 75)],
    })
  }
  useEffect(() => {
    const handle = () => setLab(location.hash === "#lab")
    window.addEventListener("hashchange", handle)
    return () => window.removeEventListener("hashchange", handle)
  }, [])
  async function save() {
    setSaving(true)
    try {
      await savePrint(printProps(art))
    } catch (err) {
      report(err)
    } finally {
      setSaving(false)
    }
  }
  return (
    <>
      <header>
        <a className="brand" href="#studio">
          <img src="./icon.svg" alt="" />
          Orbit Press
        </a>
        <nav>
          <a href="#studio" aria-current={!lab}>
            <PanelsTopLeft />
            设计工作台
          </a>
          <a href="#lab" aria-current={lab}>
            <Code2 />
            组件实验室
          </a>
        </nav>
        {!lab ? (
          <div className="commands">
            <button className="secondary" onClick={shuffle}>
              <Shuffle />
              随机生成
            </button>
            <button className="primary" onClick={save} disabled={saving}>
              {saving ? <Loader /> : <Download />}导出 PNG
            </button>
          </div>
        ) : (
          <div className="commands">
            <a href="#studio" className="primary">
              返回工作台
              <ArrowUpRight />
            </a>
          </div>
        )}
      </header>
      {lab ? (
        <Lab report={report} />
      ) : (
        <div className="studio">
          <Preview
            {...{ art, patch, record, undo, redo, report }}
            canUndo={!!history.previous.length}
            canRedo={!!history.next.length}
          />
          <Panel {...{ art, patch, record, change }} reset={() => change(base)} />
        </div>
      )}
      {error && (
        <div role="alert">
          {error}
          <button aria-label="关闭" onClick={() => setError("")}>
            <X />
          </button>
        </div>
      )}
    </>
  )
}
createRoot(document.getElementById("root")).render(
  <StrictMode>
    <App />
  </StrictMode>,
)
