import { openAudioSettings } from '../../bridge/engine';
import { Button } from '../../components/ui/Button';
import { GearIcon } from '../../components/ui/GearIcon';

/** Opens the native audio settings, at the right end of the top bar. The tooltip shows below the
    line of the knobs' labels, so it covers none of them. */
export function AudioSettingsButton() {
  return (
    <div className="relative shrink-0">
      <Button
        variant="hardware"
        aria-label="Audio settings"
        onClick={() => {
          void openAudioSettings();
        }}
        className="peer w-8 px-0"
      >
        <GearIcon />
      </Button>
      <span
        aria-hidden="true"
        className="pointer-events-none invisible absolute top-full right-0 mt-6 rounded-sm border border-line-strong bg-well px-1.5 py-0.5 text-[11px] whitespace-nowrap text-ink-soft peer-hover:visible peer-focus-visible:visible"
      >
        Audio settings
      </span>
    </div>
  );
}
