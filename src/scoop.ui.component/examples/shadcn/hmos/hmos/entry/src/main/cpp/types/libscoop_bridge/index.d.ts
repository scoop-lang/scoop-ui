export interface ViewState {
  scale: number;
  textScale: number;
  x: number;
  y: number;
  top: number;
  left: number;
  bottom: number;
  right: number;
  width: number;
  height: number;
  focused: boolean;
  dark: boolean;
  reduced: boolean;
  rtl: boolean;
  language: string;
}
export const connect: (context: Object) => void;
export const update: (state: ViewState) => void;
export const activity: (foreground: boolean) => void;
export const unbind: () => void;
export const close: () => void;
export const key: (code: number, pressed: boolean, unicode: number, flags: number) => void;
export const keyboard: (state: number, x: number, y: number, width: number, height: number) => void;
export const keyboardVisible: () => boolean;
