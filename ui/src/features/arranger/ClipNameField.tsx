import { renameClip } from '../../bridge/engine';
import { libraryLimits } from '../../bridge/messages';
import { fieldClass } from '../../components/ui/styles';
import { cn } from '../../lib/cn';

interface ClipNameFieldProps {
  clipId: string;
  name: string;
  className?: string;
}

/** The clip's name as a text field: it renames the clip when the field is left or Enter is
    pressed; Escape gives the old name back. One rename is one undo step. */
export function ClipNameField({ clipId, name, className }: ClipNameFieldProps) {
  return (
    <input
      // A new name from elsewhere (undo, the other field) replaces what is typed here.
      key={name}
      aria-label="Clip name"
      defaultValue={name}
      maxLength={libraryLimits.maxNameLength}
      onBlur={(event) => {
        const value = event.target.value;
        if (value.trim() === '') event.target.value = name;
        else renameClip(clipId, value);
      }}
      onKeyDown={(event) => {
        if (event.key === 'Enter') event.currentTarget.blur();
        if (event.key === 'Escape') {
          event.currentTarget.value = name;
          event.currentTarget.blur();
        }
      }}
      className={cn(fieldClass, className)}
    />
  );
}
