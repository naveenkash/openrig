// Preferences: what the interface's instrument input takes at full scale, so a guitar reaches the gear
// at the level it would reach the real thing.
import { Dropdown } from '../components/Dropdown';
import rules from '../bridge/generated/rig.json';
import { INTERFACES } from '../state/interfaces';
import { useSetting } from '../state/settings';
import { fieldClass, prefsItemClass, prefsTextClass } from '../ui/classes';

const { fullScaleDbu, lowestDbu: LOWEST, highestDbu: HIGHEST } = rules.inputLevel;

export function InputLevelSetting() {
  const [level, setLevel] = useSetting<number | null>('interfaceInputDbu', null);
  // Several interfaces share a figure, so which one was picked is kept beside it.
  const [picked, setPicked] = useSetting('interfaceName', '');
  const known = INTERFACES.find((i) => i.name === picked && i.dbu === level);
  const change = level === null ? null : Math.round((level - fullScaleDbu) * 10) / 10;
  return (
    <section className={`${prefsItemClass} [&&]:items-start`}>
      <div className={prefsTextClass}>
        <h3>Instrument input level</h3>
        <p>
          The loudest signal your interface’s instrument input takes with its gain knob at its lowest: its manual gives it in dBu, as the maximum input level.
          With it, your guitar drives every amp as hard as it would drive the real one. Play with that knob at its lowest, or take what you add off this figure.
        </p>
        <p className="[&&]:mt-6 [&&]:text-[#d8d4cb]" role="status">
          {change === null
            ? 'Not set: the input is used as it comes.'
            : change === 0
              ? 'The input is used as it comes.'
              : `The input is turned ${change > 0 ? 'up' : 'down'} ${Math.abs(change)} dB.`}
        </p>
      </div>
      <div className="flex flex-col gap-6 w-200 flex-none">
        <Dropdown
          aria-label="Interface"
          value={level === null ? '' : known ? known.name : 'other'}
          onChange={(e) => {
            const chosen = INTERFACES.find((i) => i.name === e.target.value);
            if (chosen) setLevel(chosen.dbu);
            else if (e.target.value === '') setLevel(null);
            setPicked(chosen?.name ?? '');
          }}
        >
          <option value="">Not set</option>
          {INTERFACES.map((i) => (
            <option key={i.name} value={i.name}>
              {i.name}
            </option>
          ))}
          <option value="other" disabled>
            Another interface
          </option>
        </Dropdown>
        <label className="flex items-center gap-6 text-[12px] text-muted">
          <input
            className={`${fieldClass} w-80! tabular-nums`}
            type="number"
            aria-label="Instrument input level in dBu"
            min={LOWEST}
            max={HIGHEST}
            step={0.1}
            placeholder="–"
            value={level ?? ''}
            onChange={(e) => {
              const n = Number(e.target.value);
              if (e.target.value === '') setLevel(null);
              else if (Number.isFinite(n) && n >= LOWEST && n <= HIGHEST) setLevel(Math.round(n * 10) / 10);
            }}
          />
          dBu at full scale
        </label>
      </div>
    </section>
  );
}
