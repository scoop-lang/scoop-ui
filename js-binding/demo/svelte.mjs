import { mount, unmount } from "svelte"
import Consumer from "./Consumer.svelte"
export function attach(host, initial, change, onError) {
  const instance = mount(Consumer, { target: host, props: { initial, change, onError } })
  return { set: (value) => instance.set(value), close: () => unmount(instance) }
}
