import { useEffect } from 'react';
import { togglePlayback } from '../../bridge/engine';

const nonTextInputTypes = new Set(['checkbox', 'radio', 'range', 'button', 'submit', 'reset']);

/** Fields where Space types or opens a list, so it must keep its usual meaning there. */
function isTextEntry(target: EventTarget | null): boolean {
  if (target instanceof HTMLInputElement) return !nonTextInputTypes.has(target.type);
  return (
    target instanceof HTMLTextAreaElement ||
    target instanceof HTMLSelectElement ||
    (target instanceof HTMLElement && target.isContentEditable)
  );
}

/** Space starts and stops playback anywhere in the window except in text fields
    (docs/PLAN_M2.md). It also keeps a focused button or checkbox from reacting to it. */
export function useSpaceToTogglePlayback() {
  useEffect(() => {
    const handleKeyDown = (event: KeyboardEvent) => {
      if (event.key !== ' ' || isTextEntry(event.target)) return;
      event.preventDefault();
      if (!event.repeat) void togglePlayback();
    };

    window.addEventListener('keydown', handleKeyDown);
    return () => {
      window.removeEventListener('keydown', handleKeyDown);
    };
  }, []);
}
