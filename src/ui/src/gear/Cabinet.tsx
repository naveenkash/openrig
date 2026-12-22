// The gear that fills the stage by itself: an amp head, a capture or a cab.
import { btnClass } from '../ui/classes';
import type { NodeInfo } from '../bridge/types';
import { ToggleSwitch } from '../components/Controls';
import { Knob } from '../components/Knob';
import { CloseIcon, FolderIcon } from '../components/icons';
import { useRig } from '../state/rig';
import { AmpHead, CaptureAmp } from './AmpHead';
import { CabBox } from './CabBox';
import { CabRoom } from './CabRoom';
import { Screws, statusText, useNodeActions } from './faceParts';

// A cab that plays an IR file (F7): the file display and the cab's tone.
// Built-in cabs get the cab room instead (CabRoom.tsx).
export function Cabinet({ node }: { node: NodeInfo }) {
  const rig = useRig();
  const { set } = useNodeActions(node);
  if (node.status.builtIn === true) return <CabRoom node={node} />;
  const on = node.params.find((p) => p.id === 'on');
  const tone = node.params.filter((p) => p.kind === 'continuous');
  const toggles = node.params.filter((p) => p.kind === 'toggle' && p.id !== 'on');
  const irName = (node.status.irName as string) || '';
  return (
    <div className="cab-scene">
      <div className="cab-scene__cab">
        <CabBox node={node} />
      </div>
      <div className="cab-panel">
        <Screws />
        <div className="cab-panel__head">
          <span className="cab-panel__title">Impulse response</span>
          {on && <ToggleSwitch param={on} onChange={set(on)} label="Cab" />}
        </div>
        <div className="cab-panel__section">
          <div className="lcd">
            <div className="lcd__title">{irName || (node.status.status === 'loading' ? 'Loading…' : 'No IR loaded')}</div>
            <div className={`lcd__meta${node.status.status === 'failed' ? ' is-error' : ''}`}>
              {node.status.status === 'failed'
                ? statusText(node)
                : irName
                  ? `${node.status.stereo ? 'Stereo' : 'Mono'} · ${(((node.status.irLength as number) / (node.status.irSampleRate as number)) * 1000).toFixed(0)} ms · ${((node.status.irSampleRate as number) / 1000).toFixed(1)} kHz`
                  : 'Load a .wav impulse response (mono or stereo, up to 500 ms)'}
            </div>
          </div>
          <div className="cab-panel__buttons">
            <button
              type="button"
              className={`${btnClass} is-accent is-small is-icon`}
              title="Choose a .wav impulse response from disk"
              onClick={() => rig.browseFile(node.id)}
            >
              <FolderIcon />
              Load IR…
            </button>
            <button
              type="button"
              className={`${btnClass} is-small is-icon`}
              title="Unload the impulse response"
              disabled={!irName}
              onClick={() => rig.clearFile(node.id)}
            >
              <CloseIcon />
              Clear
            </button>
          </div>
        </div>
        <div className="cab-panel__rule" />
        <span className="cab-panel__title">Cabinet</span>
        <div className="cab-panel__grid">
          {tone.map((p) => (
            <Knob key={p.id} param={p} onChange={set(p)} look="rack" size={38} />
          ))}
          {toggles.map((p) => (
            <ToggleSwitch key={p.id} param={p} onChange={set(p)} />
          ))}
        </div>
      </div>
    </div>
  );
}

// An amp slot's or a cab slot's unit, filling the stage.
export function GearFace({ node }: { node: NodeInfo }) {
  if (node.type === 'nam') return <CaptureAmp node={node} />;
  return node.category === 'cab' ? <Cabinet node={node} /> : <AmpHead node={node} />;
}
