// Shown after a preset from another program was imported. One row for each
// part of the file: what it was called there, what it is in OpenRig now, and
// which of its settings came across.
import {
  btnClass,
  importReportCellClass,
  importReportDetailClass,
  importReportNameClass,
  importReportSetClass,
  importReportSetLabelClass,
  importReportTagClass,
  modalMessageClass,
} from '../ui/classes';
import { Modal } from '../components/Modal';
import { useRig } from '../state/rig';
import type { ImportLine } from '../bridge/types';

const plural = (n: number, one: string, many: string) => `${n} ${n === 1 ? one : many}`;

function Target({ line }: { line: ImportLine }) {
  if (line.kind === 'skipped')
    return (
      <div className={importReportCellClass}>
        <span className={`${importReportNameClass} is-none`}>Left out</span>
        <span className={importReportDetailClass}>{line.detail || line.text}</span>
      </div>
    );
  return (
    <div className={importReportCellClass}>
      <span className={importReportNameClass}>{line.target || line.source}</span>
      {/* An older engine sends only the sentence. */}
      <span className={importReportDetailClass}>{line.target ? line.detail : line.text}</span>
    </div>
  );
}

function Settings({ line }: { line: ImportLine }) {
  const carried = line.carried ?? [];
  const missed = line.missed ?? [];
  if (line.kind === 'skipped') return <div className={`${importReportCellClass} is-quiet`}>&ndash;</div>;
  if (line.kind === 'carried') return <div className={`${importReportCellClass} is-kept`}>As in the file</div>;
  return (
    <div className={importReportCellClass}>
      {carried.length > 0 && (
        <div className={importReportSetClass}>
          <span className={importReportSetLabelClass}>Copied</span>
          <span className="flex flex-wrap gap-4">
            {carried.map((c) => (
              <span
                key={c}
                className="py-1 px-7 rounded-[3px] bg-[rgba(143,214,148,0.1)] [box-shadow:inset_0_0_0_1px_rgba(143,214,148,0.22)] text-[#d9eedb] text-[11.5px] tabular-nums"
              >
                {c}
              </span>
            ))}
          </span>
        </div>
      )}
      {missed.length > 0 && (
        <div className={`${importReportSetClass} is-missed`}>
          <span className={importReportSetLabelClass}>Not copied</span>
          <span className="text-[#c4c0b7] text-[11.5px] text-pretty">{missed.join('; ')}</span>
        </div>
      )}
      {carried.length === 0 && <span className="text-[#7f838b]">OpenRig&rsquo;s defaults</span>}
    </div>
  );
}

export function ImportReportDialog() {
  const rig = useRig();
  const report = rig.importReport;
  if (!report) return null;
  const parts = report.lines.filter((l) => l.kind !== 'note');
  const notes = report.lines.filter((l) => l.kind === 'note');
  const gear = parts.filter((l) => l.kind !== 'carried' || (l.target !== 'Tempo' && l.target !== 'Mixer' && l.source !== 'Tempo' && l.source !== 'Mixer'));
  const skipped = gear.filter((l) => l.kind === 'skipped').length;
  const copied = gear.filter((l) => l.kind === 'substituted' && (l.carried?.length ?? 0) > 0).length;
  const defaults = gear.filter((l) => l.kind === 'substituted' && (l.carried?.length ?? 0) === 0).length;
  return (
    <Modal
      title="Imported and rebuilt"
      width={760}
      onClose={rig.dismissImportReport}
      footer={
        <button type="button" className={`${btnClass} is-accent`} onClick={rig.dismissImportReport}>
          OK
        </button>
      }
    >
      <p className={modalMessageClass}>
        <strong>{report.name}</strong> was saved to your presets, rebuilt from OpenRig&rsquo;s own gear.
      </p>
      <div className="flex flex-wrap gap-y-6 gap-x-18 mt-10 text-[12px] text-[#a9a59c] [&_b]:text-[#f1ede4] [&_b]:font-semibold [&_b]:tabular-nums">
        <span>
          <b>{gear.length}</b> {gear.length === 1 ? 'part' : 'parts'} in the file
        </span>
        <span>
          <b>{gear.length - skipped}</b> rebuilt
        </span>
        <span>
          <b>{copied}</b> with settings copied
        </span>
        <span>
          <b>{defaults}</b> at OpenRig&rsquo;s defaults
        </span>
        <span className={skipped > 0 ? '[&_b]:text-[#ffb27a]' : undefined}>
          <b>{skipped}</b> left out
        </span>
      </div>
      <div
        className="mx-0 mt-12 mb-14 rounded-[6px] bg-[rgba(0,0,0,0.22)] [box-shadow:0_0_0_1px_#000,inset_0_1px_0_rgba(255,255,255,0.03)]"
        role="table"
        aria-label={`What ${plural(parts.length, 'part', 'parts')} of the file became`}
      >
        <div
          className="grid grid-cols-[minmax(0,0.8fr)_18px_minmax(0,1.15fr)_minmax(0,1.25fr)] gap-12 py-10 px-14 pt-8 pb-7 [border-bottom:1px_solid_rgba(0,0,0,0.6)] bg-[rgba(255,255,255,0.025)] [border-radius:6px_6px_0_0] font-display font-bold text-[10.5px] tracking-[0.1em] uppercase text-[#8d9199]"
          role="row"
        >
          <span role="columnheader">In the file</span>
          <span aria-hidden="true" />
          <span role="columnheader">In OpenRig now</span>
          <span role="columnheader">Settings</span>
        </div>
        {parts.map((l, i) => (
          <div
            key={i}
            role="row"
            className={`importReportRow group/importReportRow grid grid-cols-[minmax(0,0.8fr)_18px_minmax(0,1.15fr)_minmax(0,1.25fr)] gap-12 py-10 px-14 [align-items:start] text-[12.5px] leading-[1.45] [.importReportRow+&]:[border-top:1px_solid_rgba(255,255,255,0.05)] is-${l.kind}`}
          >
            <div className={importReportCellClass} role="cell">
              <span className={importReportNameClass}>{l.source}</span>
              {(l.where || l.off) && (
                <span className="flex flex-wrap gap-4">
                  {l.where && <span className={importReportTagClass}>{l.where}</span>}
                  {l.off && <span className={importReportTagClass}>Off</span>}
                </span>
              )}
            </div>
            <span className="text-[#6f737b] text-[14px] leading-[1.35] text-center group-[.is-skipped]/importReportRow:text-[#ffb27a]" aria-hidden="true">
              {l.kind === 'skipped' ? '\u00d7' : '\u2192'}
            </span>
            <Target line={l} />
            <Settings line={l} />
          </div>
        ))}
      </div>
      {notes.map((l, i) => (
        <p key={i} className={`${modalMessageClass} importReportNote text-[12.5px] [&&]:text-[#a9a59c] [.importReportNote+&]:mt-8`}>
          {l.text}
        </p>
      ))}
    </Modal>
  );
}
