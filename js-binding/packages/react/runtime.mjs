import { createElement, forwardRef, useImperativeHandle, useLayoutEffect, useRef, useState } from "react"

const capital = (name) => name[0].toUpperCase() + name.slice(1)
export function component(definition, mountWidget) {
  const { name, inputs, models } = definition.spec
  const changes = new Map(
    models.map((m) => [m.input, m.primary ? "onChange" : "on" + capital(m.input) + "Change"]),
  )
  const Component = forwardRef((props, ref) => {
    const host = useRef(null)
    const current = useRef(null)
    const [ack, confirm] = useState(null)
    const snapshot = () => Object.fromEntries(inputs.map((p) => [p.name, props[p.name]]))
    useImperativeHandle(
      ref,
      () => ({
        focus() {
          current.current?.focus()
        },
        get ready() {
          return current.current?.ready
        },
      }),
      [],
    )
    useLayoutEffect(() => {
      const controller = mountWidget(host.current, definition, {
        inputs: snapshot(),
        entry: props.entry,
        renderer: props.renderer,
      })
      current.current = controller
      return () => {
        current.current = null
        controller.dispose()
      }
    }, [props.entry, props.renderer])

    // Publish callbacks and values only from a committed tree. Even a rejected edit
    // gets a commit via confirm(), without changing the identity of the host.
    useLayoutEffect(() => {
      const controller = current.current
      controller.setListeners({
        onError: props.onError,
        onEvent({ name, args }) {
          props["on" + capital(name)]?.(...args)
        },
        onEdit({ field, value, id, epoch }) {
          try {
            props[changes.get(field)]?.(value)
          } finally {
            if (current.current === controller) confirm({ controller, through: id, epoch })
          }
        },
      })
      controller.commit(snapshot(), ack?.controller === controller ? ack : undefined)
    })
    return createElement("div", {
      ...props.hostProps,
      className: props.className,
      style: props.style,
      ref: host,
    })
  })
  Component.displayName = name
  return Component
}
