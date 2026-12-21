/** Velocity for keyboard activation and pads without a measurable size. */
export const keyboardVelocity = 100;

/** MIDI velocity from the vertical click position: 127 at the top edge, 1 at the bottom edge. */
export function velocityFromPosition(
  clientY: number,
  pad: { top: number; height: number },
): number {
  if (!(pad.height > 0)) return keyboardVelocity;

  const fromBottom = Math.min(Math.max((pad.top + pad.height - clientY) / pad.height, 0), 1);
  return Math.round(1 + fromBottom * 126);
}
