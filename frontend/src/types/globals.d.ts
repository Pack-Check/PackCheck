declare global {
  interface Window {
    // Stored by the marketing homepage for AuthModal scroll lock.
    // Structural shape kept compatible with the `lenis` package Window augmentation.
    lenis: (Window["lenis"] & {
      stop: () => void;
      start: () => void;
      destroy: () => void;
      raf: (time: number) => void;
    }) | null;
  }
}

export {};
