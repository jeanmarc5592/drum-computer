/** Keeps the pointer from selecting text until it is released. Call it when a press starts a drag:
    without it, the WebView selects everything the pointer passes, also when the dragged control
    itself cannot be selected. */
export function blockTextSelection(): void {
  const prevent = (event: Event) => {
    event.preventDefault();
  };
  const allow = () => {
    document.removeEventListener('selectstart', prevent);
    window.removeEventListener('pointerup', allow);
    window.removeEventListener('pointercancel', allow);
  };

  document.addEventListener('selectstart', prevent);
  window.addEventListener('pointerup', allow);
  window.addEventListener('pointercancel', allow);
}
