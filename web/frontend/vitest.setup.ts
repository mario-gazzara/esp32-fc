// Aggiunge a expect() i matcher come toBeInTheDocument(). Con `globals: true`
// Testing Library pulisce anche il DOM dopo ogni test.
import "@testing-library/jest-dom/vitest";

// jsdom non ha ResizeObserver, e alcuni componenti di Base UI lo usano.
class NoResize {
  observe() {}
  unobserve() {}
  disconnect() {}
}

globalThis.ResizeObserver ??= NoResize as unknown as typeof ResizeObserver;
