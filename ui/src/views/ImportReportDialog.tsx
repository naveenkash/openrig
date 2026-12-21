// Shown after a preset from another program was imported. One row for each
// part of the file: what it was called there, what it is in OpenRig now, and
// which of its settings came across.
import { Modal } from '../components/Modal';
import { useRig } from '../state/rig';
import type { ImportLine } from '../bridge/types';

const plural = (n: number, one: string, many: string) => `${n} ${n === 1 ? one : many}`;

function Target({ line }: { line: ImportLine }) {
  if (line.kind === 'skipped')
    return (
      <div className="import-report__cell">
        <span className="import-report__name import-report__name--none">Left out</span>
        <span className="import-report__detail">{line.detail || line.text}</span>
      </div>
    );
  return (
    <div className="import-report__cell">
      <span className="import-report__name">{line.target || line.source}</span>
      {/* An older engine sends only the sentence. */}
      <span className="import-report__detail">{line.target ? line.detail : line.text}</span>
    </div>
  );
}

function Settings({ line }: { line: ImportLine }) {
  const carried = line.carried ?? [];
  const missed = line.missed ?? [];
  if (line.kind === 'skipped') return <div className="import-report__cell import-report__cell--quiet">&ndash;</div>;
  if (line.kind === 'carried') return <div className="import-report__cell import-report__cell--kept">As in the file</div>;
  return (
    <div className="import-report__cell">
      {carried.length > 0 && (
        <div className="import-report__set">
          <span className="import-report__set-label">Copied</span>
          <span className="import-report__chips">
            {carried.map((c) => (
              <span key={c} className="import-report__chip">
                {c}
              </span>
            ))}
          </span>
        </div>
      )}
      {missed.length > 0 && (
        <div className="import-report__set import-report__set--missed">
          <span className="import-report__set-label">Not copied</span>
          <span className="import-report__missed">{missed.join('; ')}</span>
        </div>
      )}
      {carried.length === 0 && <span className="import-report__defaults">OpenRig&rsquo;s defaults</span>}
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
        <button type="button" className="btn btn--accent" onClick={rig.dismissImportReport}>
          OK
        </button>
      }
    >
      <p className="modal__message">
        <strong>{report.name}</strong> was saved to your presets, rebuilt from OpenRig&rsquo;s own gear.
      </p>
      <div className="import-report__summary">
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
        <span className={skipped > 0 ? 'import-report__summary--skipped' : undefined}>
          <b>{skipped}</b> left out
        </span>
      </div>
      <div className="import-report" role="table" aria-label={`What ${plural(parts.length, 'part', 'parts')} of the file became`}>
        <div className="import-report__head" role="row">
          <span role="columnheader">In the file</span>
          <span aria-hidden="true" />
          <span role="columnheader">In OpenRig now</span>
          <span role="columnheader">Settings</span>
        </div>
        {parts.map((l, i) => (
          <div key={i} role="row" className={`import-report__row import-report__row--${l.kind}`}>
            <div className="import-report__cell" role="cell">
              <span className="import-report__name">{l.source}</span>
              {(l.where || l.off) && (
                <span className="import-report__tags">
                  {l.where && <span className="import-report__tag">{l.where}</span>}
                  {l.off && <span className="import-report__tag">Off</span>}
                </span>
              )}
            </div>
            <span className="import-report__arrow" aria-hidden="true">
              {l.kind === 'skipped' ? '\u00d7' : '\u2192'}
            </span>
            <Target line={l} />
            <Settings line={l} />
          </div>
        ))}
      </div>
      {notes.map((l, i) => (
        <p key={i} className="modal__message import-report__note">
          {l.text}
        </p>
      ))}
    </Modal>
  );
}
