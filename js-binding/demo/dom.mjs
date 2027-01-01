import { Rating, mountWidget } from "../dist/widgets/dom/index.mjs"
export function attach(host, value, change, onError) {
  const widget = mountWidget(host, Rating, {
    inputs: { value },
    onError,
    onEdit(edit) {
      change(edit.value)
      widget.commit({ value: edit.value }, { through: edit.id, epoch: edit.epoch })
    },
  })
  return { set: (value) => widget.commit({ value }), close: () => widget.dispose() }
}
