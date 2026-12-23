import { songParts } from '../../bridge/messages';
import { useAppStore } from '../../store/appStore';
import { stylesOf, timeSignaturesOf } from './libraryModel';

const selectClass = 'rounded-md bg-surface px-2 py-1';

export function LibraryFilters() {
  const grooves = useAppStore((state) => state.libraryGrooves);
  const filter = useAppStore((state) => state.libraryFilter);
  const filterChanged = useAppStore((state) => state.libraryFilterChanged);

  return (
    <div className="flex flex-wrap items-center gap-4 text-sm">
      <label className="flex items-center gap-2">
        Search
        <input
          type="search"
          value={filter.search}
          onChange={(event) => {
            filterChanged({ search: event.target.value });
          }}
          className="w-48 rounded-md bg-surface px-2 py-1"
        />
      </label>
      <label className="flex items-center gap-2">
        Style
        <select
          value={filter.style}
          onChange={(event) => {
            filterChanged({ style: event.target.value });
          }}
          className={selectClass}
        >
          <option value="">All styles</option>
          {stylesOf(grooves).map((style) => (
            <option key={style} value={style}>
              {style}
            </option>
          ))}
        </select>
      </label>
      <label className="flex items-center gap-2">
        Part
        <select
          value={filter.part}
          onChange={(event) => {
            filterChanged({ part: event.target.value });
          }}
          className={selectClass}
        >
          <option value="">All parts</option>
          {songParts.map((part) => (
            <option key={part} value={part}>
              {part}
            </option>
          ))}
        </select>
      </label>
      <label className="flex items-center gap-2">
        Time
        <select
          value={filter.timeSignature}
          onChange={(event) => {
            filterChanged({ timeSignature: event.target.value });
          }}
          className={selectClass}
        >
          <option value="">All</option>
          {timeSignaturesOf(grooves).map((label) => (
            <option key={label} value={label}>
              {label}
            </option>
          ))}
        </select>
      </label>
      <label className="flex items-center gap-2">
        Show
        <select
          value={filter.source}
          onChange={(event) => {
            filterChanged({ source: event.target.value });
          }}
          className={selectClass}
        >
          <option value="">All grooves</option>
          <option value="shipped">Shipped grooves</option>
          <option value="user">My grooves</option>
        </select>
      </label>
    </div>
  );
}
