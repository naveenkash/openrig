// Shown after a rack preset from another program was imported: what each of
// its components became, what was left out, and that it's a translation.
import { Modal } from '../components/Modal';
import { useRig } from '../state/rig';
import type { ImportReport } from '../bridge/types';

const kindLabel: Record<ImportReport['lines'][number]['kind'], string> = {
  carried: 'Kept',
  substituted: 'Replaced',
  skipped: 'Left out',
  note: '',
};

export function ImportReportDialog() {
  const rig = useRig();
  const report = rig.importReport;
  if (!report) return null;
  const parts = report.lines.filter((l) => l.kind !== 'note');
  const notes = report.lines.filter((l) => l.kind === 'note');
  return (
    <Modal
      title="Imported and rebuilt"
      width={620}
      onClose={rig.dismissImportReport}
      footer={
        <button type="button" className="btn btn--accent" onClick={rig.dismissImportReport}>
          OK
        </button>
      }
    >
      <p className="modal__message">
        <strong>{report.name}</strong> was saved to your presets, rebuilt from OpenRig&rsquo;s own gear. Here is what each part became.
      </p>
      <ul className="import-report">
        {parts.map((l, i) => (
          <li key={i} className={`import-report__row import-report__row--${l.kind}`}>
            <span className="import-report__kind">{kindLabel[l.kind]}</span>
            <span className="import-report__source">{l.source}</span>
            <span className="import-report__text">{l.text}</span>
          </li>
        ))}
      </ul>
      {notes.map((l, i) => (
        <p key={i} className="modal__message import-report__note">
          {l.text}
        </p>
      ))}
    </Modal>
  );
}
