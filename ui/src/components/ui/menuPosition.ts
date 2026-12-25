/** Space kept between the menu and the window's edges, and between the menu and its button. */
const edgeGap = 8;
const buttonGap = 4;

/** Where the menu goes: below its button, right edges aligned, moved left, right or above the
    button as far as needed to stay inside the window. */
export function menuPosition(
  button: DOMRect,
  menu: { width: number; height: number },
  window: { width: number; height: number },
): { left: number; top: number } {
  const maxLeft = window.width - menu.width - edgeGap;
  const left = Math.max(edgeGap, Math.min(button.right - menu.width, maxLeft));
  const below = button.bottom + buttonGap;
  const above = button.top - buttonGap - menu.height;
  const top = below + menu.height + edgeGap <= window.height || above < edgeGap ? below : above;
  return { left, top };
}
