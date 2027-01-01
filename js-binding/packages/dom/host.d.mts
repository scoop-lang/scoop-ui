export type Definition<I, M, E> = {
  readonly spec: { readonly name: string }
  readonly contract: string
  readonly types?: [I, M, E]
}
export type Listeners<M, E> = {
  onEdit?: (edit: M) => void
  onEvent?: (event: E) => void
  onError?: (error: unknown) => void
}
export interface MountOptions {
  entry?: string | URL
  renderer?: "raster" | "auto" | "webgl2" | "webgpu"
}
export interface Controller<I, M, E> {
  readonly ready: Promise<void>
  readonly done: Promise<void>
  commit(inputs: I, options?: { through?: number; epoch?: number }): void
  reset(inputs: I): void
  setListeners(listeners: Listeners<M, E>): void
  focus(): void
  dispose(): void
}
export declare function mountWidget<I, M, E>(
  host: HTMLElement,
  definition: Definition<I, M, E>,
  options: MountOptions & Listeners<NoInfer<M>, NoInfer<E>> & { inputs: NoInfer<I> },
): Controller<I, M, E>
