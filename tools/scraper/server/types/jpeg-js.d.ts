declare module 'jpeg-js' {
  export interface RawImageData {
    width: number;
    height: number;
    data: Uint8Array;
  }
  export function decode(jpegData: Buffer | Uint8Array, opts?: { useTArray?: boolean }): RawImageData;
}
