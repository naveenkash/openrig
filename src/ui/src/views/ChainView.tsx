// The chain strip (the reference app's Chain View): the whole signal path left to
// right, drawn as lit lines. The main path is yellow; the amp's effects loop
// dips under the gear in it; split chains hang their extra branches below in
// orange; the DI path leaves its blue box and runs underneath [M 3.7]. Click to show a block in the Gear View, drag gear in from the
// browser, drag blocks to reorder or off the strip to remove them,
// right-click for a menu. While gear is dragged, the line turns white where it fits.
import { chainClass, chainIconClass } from '../ui/classes';
import { useState, type ReactNode } from 'react';
import type { ChainType, NodeInfo, ZoneInfo } from '../bridge/types';
import { useRig } from '../state/rig';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { ChainTypeIcon, MixerIcon, SplitIcon, TunerIcon } from './ChainIcons';
import { Wires, type Tone } from './ChainWires';
import { Zone, type Picking } from './ChainZone';
import { SlotMenu } from './SlotMenu';
import { useUnitMenu } from './useUnitMenu';

const chainTypes: { id: ChainType; label: string }[] = [
  { id: 'single', label: 'Single chain' },
  { id: 'split2', label: 'Two-way split' },
  { id: 'split3', label: 'Three-way split (wet/dry/wet)' },
  { id: 'parallel', label: 'Parallel (stereo)' },
];

type OpenMenu = (e: React.MouseEvent, items: MenuItem[]) => void;

export function ChainView() {
  const rig = useRig();
  const [menu, setMenu] = useState<{ x: number; y: number; items: MenuItem[] } | null>(null);
  const [picking, setPicking] = useState<Picking | null>(null);
  const unitMenu = useUnitMenu();
  if (!rig.rig) return <div className={`chain ${chainClass}`} />;
  const snapshot = rig.rig;
  const type = snapshot.chainType;
  const compact = type !== 'single';
  const tunerOn = (snapshot.globals.find((g) => g.id === 'global.tuner')?.value ?? 0) >= 0.5;
  const zone = (id: string) => snapshot.zones.find((z) => z.id === id);
  const branchZones = (b: number) => snapshot.zones.filter((z) => z.stage === 'branch' && z.lane === b);
  const branches = new Set(snapshot.zones.filter((z) => z.stage === 'branch').map((z) => z.lane)).size;
  const di = zone('di');
  const split = zone('split');
  const master = zone('master');
  const mixer = rig.mixer;
  const diAfter = (mixer?.params.find((p) => p.id === 'di.tap')?.value ?? 0) >= 0.5;
  const diOn = (mixer?.params.find((p) => p.id === 'di.mute')?.value ?? 1) < 0.5;

  const openMenu: OpenMenu = (e, items) => {
    e.preventDefault();
    setMenu({ x: e.clientX, y: e.clientY, items });
  };
  const nodeMenu = (e: React.MouseEvent, node: NodeInfo, zone: ZoneInfo) => {
    rig.select({ kind: 'node', id: node.id });
    const at = { x: e.clientX, y: e.clientY };
    const after = zone.nodes.indexOf(node.id) + 1;
    openMenu(e, [
      { label: 'Change model…', action: () => setPicking({ ...at, zone, node }) },
      ...(zone.nodes.length < zone.capacity ? [{ label: 'Add after this…', action: () => setPicking({ ...at, zone, index: after }) }] : []),
      ...unitMenu(node),
    ]);
  };
  const zoneEl = (z: ZoneInfo | undefined, small = compact) => (z ? <Zone key={z.id} zone={z} compact={small} onMenu={nodeMenu} onPick={setPicking} /> : null);

  // Before the split: one stomp zone, or Parallel's left and right inputs.
  const pre =
    type === 'parallel' ? (
      <Lanes>
        {[0, 1].map((side) => (
          <Lane key={side} tone="main" tag={side === 0 ? 'L' : 'R'}>
            {zoneEl(snapshot.zones.find((z) => z.stage === 'pre' && z.lane === side))}
          </Lane>
        ))}
      </Lanes>
    ) : (
      zoneEl(zone('pre'))
    );

  // From the split to the mixer: the stereo effects, then the branches.
  const tags = type === 'parallel' ? ['L', 'R'] : ['A', 'B', 'C'];
  const body = (
    <>
      {split && zoneEl(split)}
      {branches > 1 && type !== 'parallel' && (
        <span className={`${chainIconClass} is-split`} title="The signal splits here into the paths below" aria-hidden="true">
          <SplitIcon />
        </span>
      )}
      {branches > 1 ? (
        <Lanes>
          {Array.from({ length: branches }, (_, b) => (
            <Lane key={b} tone={b === 0 || type === 'parallel' ? 'main' : 'branch'} tag={tags[b]}>
              {branchZones(b).map((z) => zoneEl(z))}
            </Lane>
          ))}
        </Lanes>
      ) : (
        branchZones(0).map((z) => zoneEl(z))
      )}
    </>
  );

  const withDi = (content: ReactNode) =>
    di ? (
      <Lanes>
        <Lane tone="main">
          <DiBox mixer={mixer} on={diOn} after={diAfter} onMenu={openMenu} />
          {content}
        </Lane>
        {(diOn || di.nodes.length > 0) && (
          <Lane tone="di" off={!diOn}>
            {zoneEl(di, true)}
          </Lane>
        )}
      </Lanes>
    ) : (
      content
    );

  return (
    <div className={`chain ${chainClass} is-${type} ${compact ? 'is-compact' : ''}`}>
      <div
        className="[background-color:var(--frame-1)] [background-image:linear-gradient(rgba(255,255,255,0.035),rgba(0,0,0,0.18))] flex flex-col justify-center gap-4 py-8 px-12 [border-right:1px_solid_#000] [box-shadow:var(--bevel)]"
        role="radiogroup"
        aria-label="Chain type"
      >
        {chainTypes.map((t) => (
          <button
            key={t.id}
            type="button"
            role="radio"
            aria-checked={type === t.id}
            aria-label={t.label}
            title={t.label}
            className={`w-44 h-36 rounded-[3px] border-0 cursor-pointer grid place-items-center p-0 bg-[#3b3c40] text-[#f2f2f2] [transition:background-color_0.12s,color_0.12s] hover:[background:#47484d] [&.is-on]:[background:#131416] [&.is-on]:text-[#f6a623] [&.is-on]:[&_svg]:[filter:drop-shadow(0_0_4px_rgba(246,166,35,0.6))] disabled:opacity-35 disabled:cursor-default is-${t.id} ${type === t.id ? 'is-on' : ''}`}
            onClick={() => type !== t.id && void rig.setChainType(t.id)}
          >
            <ChainTypeIcon type={t.id} />
          </button>
        ))}
      </div>
      <div
        className="flex-1 flex overflow-x-auto overflow-y-hidden min-w-0"
        onWheel={(e) => {
          if (Math.abs(e.deltaY) > Math.abs(e.deltaX)) e.currentTarget.scrollLeft += e.deltaY;
        }}
        onDragOver={(e) => {
          // Holding gear at either end of the strip brings the rest of the chain into view.
          const r = e.currentTarget.getBoundingClientRect();
          if (e.clientX < r.left + 50) e.currentTarget.scrollLeft -= 14;
          else if (e.clientX > r.right - 50) e.currentTarget.scrollLeft += 14;
        }}
      >
        <div className="[--spine:61px] [--spine-compact:33px] flex-none m-auto flex items-start gap-6 px-10 py-12 relative w-[max-content] [box-sizing:border-box] group-[.is-compact]/chain:[--spine:33px]">
          <Wires />
          <Endpoint label="IN" selected={rig.selection.kind === 'input'} onClick={() => rig.select({ kind: 'input' })} />
          <button
            type="button"
            className={`${chainIconClass} is-tuner ${rig.selection.kind === 'tuner' ? 'is-selected' : ''} ${tunerOn ? 'is-on' : ''}`}
            onClick={() => rig.select({ kind: 'tuner' })}
            title={tunerOn ? 'Tuner (on)' : 'Tuner'}
          >
            <TunerIcon />
          </button>
          {di && !diAfter ? (
            withDi(
              <>
                {pre}
                {body}
              </>,
            )
          ) : (
            <>
              {pre}
              {withDi(body)}
            </>
          )}
          <button
            type="button"
            className={`${chainIconClass} chain-icon--mixer is-mixer ${rig.selection.kind === 'mixer' ? 'is-selected' : ''}`}
            onClick={() => rig.select({ kind: 'mixer' })}
            title="Mixer"
          >
            <MixerIcon />
          </button>
          {zoneEl(master)}
          <Endpoint label="OUT" selected={rig.selection.kind === 'output'} onClick={() => rig.select({ kind: 'output' })} />
        </div>
      </div>
      {menu && <ContextMenu {...menu} onClose={() => setMenu(null)} />}
      {picking && <SlotMenu {...picking} onClose={() => setPicking(null)} />}
    </div>
  );
}

// The DI box sits on the main line where the DI is tapped; its blue line
// drops from the box and runs under everything to the mixer.
function DiBox({ mixer, on, after, onMenu }: { mixer?: NodeInfo; on: boolean; after: boolean; onMenu: OpenMenu }) {
  const rig = useRig();
  return (
    <button
      type="button"
      className={`di-chip ${chainIconClass} font-display text-[21px] font-extrabold tracking-[0.02em] [&&]:[&.is-on]:text-[#4a9eff] [&&]:[&.is-on]:border-[#3d97ff] [&.is-on]:[box-shadow:0_0_10px_rgba(50,140,255,0.45)] [&.is-on]:[text-shadow:0_0_8px_rgba(50,140,255,0.55)] ${on ? 'is-on' : ''}`}
      title={
        on
          ? `DI path, taken ${after ? 'after' : 'before'} the effects. Click for the mixer, right-click to move it or turn it off`
          : 'DI path (off). Click for the mixer, right-click to turn it on'
      }
      onClick={() => rig.select({ kind: 'mixer' })}
      onContextMenu={(e) =>
        mixer &&
        onMenu(e, [
          { label: on ? 'Turn DI off' : 'Turn DI on', action: () => rig.setParam(mixer.id, 'di.mute', on ? 1 : 0) },
          { label: `${after ? '' : '✓ '}Tap before effects`, action: () => rig.setParam(mixer.id, 'di.tap', 0) },
          { label: `${after ? '✓ ' : ''}Tap after effects`, action: () => rig.setParam(mixer.id, 'di.tap', 1) },
        ])
      }
    >
      DI
    </button>
  );
}

// Parallel paths stacked top to bottom. The first lane carries on along the
// line it came from; Wires draws how the others leave it and come back.
function Lanes({ children }: { children: ReactNode }) {
  return <div className="lanes relative flex flex-col gap-6">{children}</div>;
}

function Lane({ tone, tag, off, children }: { tone: Tone; tag?: string; off?: boolean; children: ReactNode }) {
  return (
    <div
      className={`lane [--cable-y:var(--spine)] relative flex items-start gap-8 py-0 px-12 [&&&]:in-[.lane]:py-0 [&&&]:in-[.lane]:px-12 [&.is-di]:[--cable-y:var(--spine-compact)] [&.is-di]:pl-62 is-${tone} ${off ? 'is-off' : ''}`}
      data-tone={tone}
    >
      {tag && (
        <span className="relative z-1 mt-[calc(var(--cable-y)_-_9px)] min-w-18 h-18 py-0 px-4 [box-sizing:border-box] grid place-items-center rounded-[4px] font-display text-[11px] font-extrabold tracking-[0.06em] text-[#1c1503] [background:linear-gradient(#ffe3a0,var(--path))] [box-shadow:0_1px_2px_rgba(0,0,0,0.7),0_0_0_1px_#000] [.lane.is-branch>&]:[background:linear-gradient(#ffd2a6,var(--branch))]">
          {tag}
        </span>
      )}
      {children}
    </div>
  );
}

// The two ends of the path: a lead coming in, a loudspeaker going out. No box: they are not gear.
function Endpoint({ label, selected, onClick }: { label: string; selected: boolean; onClick: () => void }) {
  return (
    <button
      type="button"
      className={`${chainIconClass} chain-icon--jack is-jack ${selected ? 'is-selected' : ''}`}
      onClick={onClick}
      aria-label={label === 'IN' ? 'Input' : 'Output'}
      title={label === 'IN' ? 'Input' : 'Output'}
    >
      <svg viewBox="0 0 32 32" width="34" height="34" aria-hidden="true">
        {label === 'IN' ? (
          // A lead: its plug at the top right, the cable doubling back under it.
          <g fill="none" stroke="currentColor" strokeLinecap="round" strokeLinejoin="round">
            <path d="M13 9.5H9.5a5 5 0 0 0 0 10h13a4.2 4.2 0 0 1 0 8.4H6" strokeWidth="2.2" />
            <rect x="13" y="6.6" width="9" height="5.8" rx="1.6" fill="currentColor" stroke="none" />
            <path d="M22 9.5h4.6" strokeWidth="2.6" />
          </g>
        ) : (
          <g fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round">
            <path d="M5 12.5h4.6L16 7v18l-6.4-5.5H5z" fill="currentColor" />
            <path d="M20.5 12.4a5.2 5.2 0 0 1 0 7.2M24 9a10 10 0 0 1 0 14" />
          </g>
        )}
      </svg>
    </button>
  );
}
