import '@testing-library/jest-dom/vitest';
import { cleanup } from '@testing-library/react';
import { afterEach, vi } from 'vitest';

vi.mock('zustand');

afterEach(() => {
  cleanup();
});

// jsdom has no pointer capture; controls that drag call it on pointerdown.
HTMLElement.prototype.setPointerCapture = () => undefined;
HTMLElement.prototype.releasePointerCapture = () => undefined;
HTMLElement.prototype.hasPointerCapture = () => false;
