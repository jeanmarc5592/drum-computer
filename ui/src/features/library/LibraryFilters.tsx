import { songParts } from '../../bridge/messages';
import { SegmentedControl } from '../../components/ui/SegmentedControl';
import { fieldClass } from '../../components/ui/styles';
import { cn } from '../../lib/cn';
import { useAppStore } from '../../store/appStore';
import { stylesOf, timeSignaturesOf } from './libraryModel';

const compactSelectClass = cn(fieldClass, 'px-1.5 text-xs');

/** Search, the style as a segmented control, and compact selects for part, time signature and
    source (docs/PLAN_DESIGN.md). */
export function LibraryFilters() {
  const grooves = useAppStore((state) => state.libraryGrooves);
  const filter = useAppStore((state) => state.libraryFilter);
  const filterChanged = useAppStore((state) => state.libraryFilterChanged);

  return (
    <div className="flex flex-col gap-2.5">
      <input
        type="search"
        aria-label="Search"
        placeholder="Search grooves"
        value={filter.search}
        onChange={(event) => {
          filterChanged({ search: event.target.value });
        }}
        className={cn(fieldClass, 'h-[34px] w-full')}
      />
      <SegmentedControl
        label="Style"
        options={[
          { value: '', label: 'All' },
          ...stylesOf(grooves).map((style) => ({ value: style, label: style })),
        ]}
        value={filter.style}
        onChange={(style) => {
          filterChanged({ style });
        }}
      />
      <div className="grid grid-cols-2 gap-1.5">
        <select
          aria-label="Part"
          value={filter.part}
          onChange={(event) => {
            filterChanged({ part: event.target.value });
          }}
          className={compactSelectClass}
        >
          <option value="">All parts</option>
          {songParts.map((part) => (
            <option key={part} value={part}>
              {part}
            </option>
          ))}
        </select>
        <select
          aria-label="Time"
          value={filter.timeSignature}
          onChange={(event) => {
            filterChanged({ timeSignature: event.target.value });
          }}
          className={compactSelectClass}
        >
          <option value="">All times</option>
          {timeSignaturesOf(grooves).map((label) => (
            <option key={label} value={label}>
              {label}
            </option>
          ))}
        </select>
        <select
          aria-label="Show"
          value={filter.source}
          onChange={(event) => {
            filterChanged({ source: event.target.value });
          }}
          className={cn(compactSelectClass, 'col-span-2')}
        >
          <option value="">All grooves</option>
          <option value="shipped">Shipped grooves</option>
          <option value="user">My grooves</option>
        </select>
      </div>
    </div>
  );
}
