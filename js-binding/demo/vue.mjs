import { createApp, h, ref, defineComponent, onMounted, onBeforeUnmount, nextTick, watch } from "vue"
import { Rating, mountWidget } from "../dist/widgets/dom/index.mjs"

const VueRating = defineComponent({
  props: { modelValue: { type: Number, required: true } },
  emits: ["update:modelValue", "error"],
  setup(props, { emit }) {
    const host = ref()
    let widget
    const snapshot = () => ({ value: props.modelValue })
    onMounted(() => {
      widget = mountWidget(host.value, Rating, {
        inputs: snapshot(),
        onEdit(edit) {
          emit("update:modelValue", edit.value)
          nextTick(() => widget.commit(snapshot(), { through: edit.id, epoch: edit.epoch }))
        },
        onError: (e) => emit("error", e),
      })
    })
    watch(
      () => props.modelValue,
      () => widget?.commit(snapshot()),
    )
    onBeforeUnmount(() => widget?.dispose())
    return () => h("div", { ref: host, class: "rating" })
  },
})
export function attach(host, initial, change, onError) {
  const score = ref(initial)
  const app = createApp(() =>
    h(VueRating, { modelValue: score.value, "onUpdate:modelValue": change, onError }),
  )
  app.mount(host)
  return {
    set: (value) => {
      score.value = value
    },
    close: () => app.unmount(),
  }
}
