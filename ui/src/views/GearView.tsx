// The Gear View (top half of the reference app's split screen): the selected item,
// large. Stomps show the whole pedalboard of their zone; racks show the
// rack they sit in; amps and cabs fill the stage.
import { ChevronIcon, LinkIcon, PowerIcon, ResetIcon, SlidersIcon } from './icons';
import { useCallback, useEffect, useLayoutEffect, useRef, useState, type ReactNode } from 'react';
import type { GearInfo, NodeInfo, ZoneInfo } from '../bridge/types';
import { Knob } from '../components/Knob';
import { CaptureAmp, GearFace, Pedal, RackUnit } from '../gear/Faceplates';
import { lookFor } from '../gear/looks';
import { BlankPanel, CarrierModule, RackEnd } from '../gear/ModuleRack';
import { currentDrag, endDrag, markDropped, startDrag, useDrag, zoneAccepts } from '../state/dnd';
import { modelMenuItems, useModelClipboard } from '../components/ModelMenu';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { useSetting } from '../state/settings';
import { MidiNode, midiMenuItems } from '../components/MidiLearn';
import { useMidi } from '../state/midi';
import { useRig } from '../state/rig';
import { Meter } from './BottomBar';
import { MixerView } from './MixerView';
import { SlotMenu } from './SlotMenu';
import { TunerView } from './TunerView';
import { Dropdown } from '../components/Dropdown';

export function GearView() {
  const rig = useRig();
  if (!rig.rig) return <div className="gear-view" />;
  const sel = rig.selection;

  let content: ReactNode = null;
  let title = '';
  if (sel.kind === 'node') {
    const node = rig.node(sel.id);
    const zone = rig.rig.zones.find((z) => z.nodes.includes(sel.id));
    if (node && zone) {
      title = node.name;
      content = <NodeStage node={node} zone={zone} />;
    }
  } else if (sel.kind === 'zone') {
    const zone = rig.rig.zones.find((z) => z.id === sel.zone);
    if (zone) {
      title = zone.label;
      content = <EmptyZone zone={zone} />;
    }
  } else if (sel.kind === 'tuner') {
    title = 'Tuner';
    content = <TunerView />;
  } else if (sel.kind === 'mixer') {
    title = 'Mixer';
    content = <MixerView />;
  } else {
    title = sel.kind === 'input' ? 'Input' : 'Output';
    content = <IoPanel which={sel.kind} />;
  }

  return (
    <div className="gear-view">
      <GearHeader title={title} />
      <Stage>{content}</Stage>
    </div>
  );
}

// Model menu with previous/next arrows, as on the reference app's gear views.
function GearHeader({ title }: { title: string }) {
  const rig = useRig();
  const sel = rig.selection;
  const [cabLink, setCabLink] = useSetting('cabLink', true);
  const [cabBypass] = useSetting('cabBypass', false);
  const node = sel.kind === 'node' ? rig.node(sel.id) : undefined;
  const zone = node ? rig.rig?.zones.find((z) => z.nodes.includes(node.id)) : undefined;
  const options = node && zone ? rig.gear.filter((g) => zoneAccepts(zone, g.category) && sameFamily(g, node)) : [];
  const index = options.findIndex((g) => g.type === node?.type);
  const step = (d: number) => {
    if (!node || options.length < 2) return;
    const next = options[(index + d + options.length) % options.length]!;
    void rig.replaceGear(node.id, next.type);
  };
  return (
    <div className="gear-header">
      {node && options.length > 1 ? (
        <>
          <button type="button" className="icon-btn" aria-label="Previous model" title="Previous model in this slot" onClick={() => step(-1)}>
            <ChevronIcon dir="left" />
          </button>
          <Dropdown className="gear-header__select" aria-label="Model" value={node.type} onChange={(e) => void rig.replaceGear(node.id, e.target.value)}>
            {groupBy(options).map(([group, items]) => (
              <optgroup key={group} label={group}>
                {items.map((g) => (
                  <option key={g.type} value={g.type}>
                    {g.name}
                  </option>
                ))}
              </optgroup>
            ))}
          </Dropdown>
          <button type="button" className="icon-btn" aria-label="Next model" title="Next model in this slot" onClick={() => step(1)}>
            <ChevronIcon dir="right" />
          </button>
        </>
      ) : (
        <div className="gear-header__title">{title}</div>
      )}
      {node && (
        <div className="gear-header__right">
          {zone && (zone.role === 'stomps' || zone.role === 'inserts') && zone.nodes.length > 1 && <BypassAll zone={zone} />}
          {node.category === 'cab' && cabBypass && (
            <span className="gear-header__note" title="Preferences › Bypass all cabs is on">
              All cabs bypassed
            </span>
          )}
          {(node.category === 'amp' || node.category === 'cab') && (
            <button
              type="button"
              className={`btn btn--small btn--icon${cabLink ? ' btn--on' : ''}`}
              aria-pressed={cabLink}
              title="Cab link: changing the amp also loads its matching cabinet"
              onClick={() => setCabLink(!cabLink)}
            >
              <LinkIcon />
              Cab Link
            </button>
          )}
          <HeaderMenu node={node} />
          <button
            type="button"
            className="btn btn--small btn--icon"
            title="Reset: put every control on this unit back to its default"
            onClick={() => rig.resetNode(node.id)}
          >
            <ResetIcon />
            Reset
          </button>
          <button
            type="button"
            className={`btn btn--small btn--icon${node.bypass ? '' : ' btn--on'}`}
            aria-pressed={!node.bypass}
            title={node.bypass ? 'Bypassed: the signal passes through untouched. Click to switch it on' : 'On. Click to bypass this unit'}
            onClick={() => rig.setBypass(node.id, !node.bypass)}
          >
            <PowerIcon />
            {node.bypass ? 'Bypassed' : 'On'}
          </button>
        </div>
      )}
    </div>
  );
}

// Stomp View: switch every unit in the zone off, or back on.
// Copy, paste and presets for the selected model.
function HeaderMenu({ node }: { node: NodeInfo }) {
  const clipboardType = useModelClipboard();
  const [menu, setMenu] = useState<{ x: number; y: number } | null>(null);
  return (
    <>
      <button
        type="button"
        className="btn btn--small btn--icon"
        aria-haspopup="menu"
        aria-label={`${node.name} settings menu`}
        title="Copy, paste and presets for this model"
        onClick={(e) => {
          const r = e.currentTarget.getBoundingClientRect();
          setMenu({ x: r.left, y: r.bottom + 4 });
        }}
      >
        <SlidersIcon />
        Settings ▾
      </button>
      {menu && <ContextMenu x={menu.x} y={menu.y} items={modelMenuItems(node, clipboardType)} onClose={() => setMenu(null)} />}
    </>
  );
}

function BypassAll({ zone }: { zone: ZoneInfo }) {
  const rig = useRig();
  const units = zone.nodes.map((id) => rig.node(id)).filter((n): n is NodeInfo => !!n);
  const anyOn = units.some((n) => !n.bypass);
  return (
    <button
      type="button"
      className="btn btn--small btn--icon"
      title={anyOn ? 'Bypass every unit in this section' : 'Switch every unit in this section on'}
      onClick={() => units.forEach((n) => rig.setBypass(n.id, anyOn))}
    >
      <PowerIcon />
      {anyOn ? 'Bypass all' : 'All on'}
    </button>
  );
}

function sameFamily(g: GearInfo, node: NodeInfo) {
  // Amps swap with amps, stomps with stomps, racks with racks.
  if (node.category === 'capture' || node.category === 'amp') return g.category === 'amp' || g.category === 'capture';
  return g.category === node.category;
}

function groupBy(items: GearInfo[]): [string, GearInfo[]][] {
  const map = new Map<string, GearInfo[]>();
  for (const g of items) map.set(g.group, [...(map.get(g.group) ?? []), g]);
  return [...map.entries()];
}

// How the stage's content is placed: its scale, and how far its base is
// from the bottom of the stage.
interface Placement {
  scale: number;
  bottom: string;
  rack: boolean;
}
const FLOOR = 0.11;

// Gear stands on the floor: its base sits FLOOR of the way up from the
// bottom, and it scales to fit the space above that.
function standOnFloor(stage: HTMLElement, content: HTMLElement): Placement | null {
  const w = content.scrollWidth;
  const h = content.scrollHeight;
  if (!w || !h) return null;
  const scale = Math.min((stage.clientWidth - 40) / w, (stage.clientHeight * (1 - FLOOR) - 28) / h, 1.6);
  return { scale: Math.max(0.4, scale), bottom: `${FLOOR * 100}%`, rack: false };
}

// A module rack takes the whole stage, edge to edge, with no room behind
// it. It is scaled to the stage's height, then widened by as many of its
// spare blank panels as it takes to reach both sides.
function fillWithRack(stage: HTMLElement, rack: HTMLElement): Placement | null {
  const spare = rack.querySelector<HTMLElement>('.module-slot--spare');
  const height = rack.offsetHeight;
  if (!spare || !height) return null;
  const fitted = spare.offsetLeft; // the rack's own end plate and slots
  const byHeight = stage.clientHeight / height;
  const spares = Math.max(0, Math.ceil((stage.clientWidth / byHeight - fitted) / spare.offsetWidth));
  const width = fitted + spares * spare.offsetWidth;
  rack.style.width = `${width}px`;
  const scale = stage.clientWidth / width;
  return { scale, bottom: `${(stage.clientHeight - height * scale) / 2}px`, rack: true };
}

// Scales its content to fit, so faceplates keep their proportions in any
// window size. The placement is written straight to the elements: it is
// measured from them, and a rack's width has to change in the same step
// as its scale.
function Stage({ children }: { children: ReactNode }) {
  const outer = useRef<HTMLDivElement>(null);
  const inner = useRef<HTMLDivElement>(null);
  const fit = useCallback(() => {
    const stage = outer.current;
    const content = inner.current;
    if (!stage || !content) return;
    const rack = content.querySelector<HTMLElement>('.lunchbox--fill');
    const placed = rack ? fillWithRack(stage, rack) : standOnFloor(stage, content);
    if (!placed) return;
    stage.toggleAttribute('data-rack', placed.rack);
    content.style.bottom = placed.bottom;
    content.style.transform = `translateX(-50%) scale(${placed.scale})`;
  }, []);
  // After every render as well as on a resize: a rack is held at a set
  // width, so gear going in or out of it does not change the content's size.
  useLayoutEffect(fit);
  useLayoutEffect(() => {
    const resized = new ResizeObserver(fit);
    if (outer.current) resized.observe(outer.current);
    if (inner.current) resized.observe(inner.current);
    return () => resized.disconnect();
  }, [fit]);
  return (
    <div className="stage" ref={outer}>
      <div className="stage__floor" />
      <div className="stage__content" ref={inner}>
        {children}
      </div>
    </div>
  );
}

function NodeStage({ node, zone }: { node: NodeInfo; zone: ZoneInfo }) {
  const rig = useRig();
  const siblings = zone.nodes.map((id) => rig.node(id)).filter((n): n is NodeInfo => !!n);
  // Stomps stand on a pedalboard. The FX loop, rack, DI and master slots are a module rack.
  if (zone.role === 'stomps' || zone.role === 'inserts') return <Board selected={node} zone={zone} units={siblings} asRack={zone.role === 'inserts'} />;
  return (
    <SwapTarget node={node} zone={zone}>
      <MidiNode id={node.id}>
        <GearFace node={node} />
      </MidiNode>
    </SwapTarget>
  );
}

// Amps and cabs: drop gear from the browser onto the stage to swap models.
function SwapTarget({ node, zone, children }: { node: NodeInfo; zone: ZoneInfo; children: ReactNode }) {
  const rig = useRig();
  const drag = useDrag();
  const [over, setOver] = useState(false);
  const canTake = drag?.kind === 'gear' && zoneAccepts(zone, drag.category);
  return (
    <div
      className={`swap-target${canTake ? ' is-armed' : ''}${canTake && over ? ' is-over' : ''}`}
      onDragOver={(e) => {
        if (!canTake) return;
        e.preventDefault();
        setOver(true);
      }}
      onDragLeave={() => setOver(false)}
      onDrop={(e) => {
        e.preventDefault();
        setOver(false);
        const item = currentDrag();
        if (item?.kind === 'gear' && canTake) {
          markDropped();
          void rig.replaceGear(node.id, item.type);
        }
      }}
    >
      {children}
    </div>
  );
}

// Controls inside a unit take the pointer, so dragging starts only from the
// unit's body.
const isControl = (t: EventTarget | null) =>
  t instanceof Element && !!t.closest('.knob__dial, button, input, select, .choice, [role="switch"], [role="slider"]');

// The Stomp View and rack: every unit of a zone side by side. Drag units to
// reorder, drop gear on a unit to replace it or on the board to add it, and
// open a unit's menu from its name.
// A rack bay with nothing fitted. One of the zone's own slots takes gear;
// a spare is only there to carry the frame to the edge of the stage.
const SPARE_BAYS = 12;
function EmptySlot({ armed, onPick, spare }: { armed?: boolean; onPick?: () => void; spare?: boolean }) {
  return (
    <div className={`module-slot${spare ? ' module-slot--spare' : ''}`} aria-hidden={spare}>
      <div className="module-slot__bay">
        <BlankPanel armed={armed} onPick={onPick} />
      </div>
      <div className="module-strip module-strip--empty" />
    </div>
  );
}

function Board({ selected, zone, units, asRack }: { selected: NodeInfo; zone: ZoneInfo; units: NodeInfo[]; asRack: boolean }) {
  const rig = useRig();
  const drag = useDrag();
  const [target, setTarget] = useState<number | 'board' | null>(null);
  const [menu, setMenu] = useState<{ x: number; y: number; items: MenuItem[] } | null>(null);
  const fromControl = useRef(false);
  const midiState = useMidi();
  const full = zone.nodes.length >= zone.capacity;
  const accepts = !!drag && zoneAccepts(zone, drag.category);
  // Whatever is in a rack slot rides in a carrier; Edit opens it on its own.
  const [editing, setEditing] = useState<number | null>(null);
  useEffect(() => {
    setEditing((open) => (open !== null && open !== selected.id ? null : open));
  }, [selected.id]);
  const opened = asRack ? units.find((n) => n.id === editing) : undefined;
  const openCarrier = (n: NodeInfo) => {
    // It stays open while it is the selected unit, so select it first.
    rig.select({ kind: 'node', id: n.id });
    setEditing(n.id);
  };

  const dropOnUnit = (unit: NodeInfo, index: number) => {
    const item = currentDrag();
    setTarget(null);
    if (!item || !zoneAccepts(zone, item.category)) return;
    markDropped();
    if (item.kind === 'gear') {
      void rig.replaceGear(unit.id, item.type);
    } else if (item.id !== unit.id) {
      // Land in the target's place: after it when moving right.
      const from = zone.nodes.indexOf(item.id);
      void rig.moveGear(item.id, zone.id, from >= 0 && from < index ? index + 1 : index);
    }
  };

  const dropOnBoard = () => {
    const item = currentDrag();
    setTarget(null);
    if (!item || !zoneAccepts(zone, item.category)) return;
    if (item.kind === 'gear' && !full) {
      markDropped();
      void rig.addGear(zone.id, item.type);
    } else if (item.kind === 'node' && (item.fromZone === zone.id || !full)) {
      markDropped();
      void rig.moveGear(item.id, zone.id);
    }
  };

  const clipboardType = useModelClipboard();
  const openMenu = (unit: NodeInfo) => (e: React.MouseEvent) => {
    const r = (e.currentTarget as HTMLElement).getBoundingClientRect();
    const family = rig.gear.filter((g) => g.category === unit.category && g.type !== unit.type);
    setMenu({
      x: r.left,
      y: r.bottom + 4,
      items: [
        // A rack module's models are in its slot menu (the name under it), so its own menu stays short.
        ...(asRack ? [] : family.slice(0, 14).map((g) => ({ label: `Swap for ${g.name}`, action: () => void rig.replaceGear(unit.id, g.type) }))),
        { label: unit.bypass ? 'Turn on' : 'Bypass', action: () => rig.setBypass(unit.id, !unit.bypass) },
        { label: 'Reset to defaults', action: () => rig.resetNode(unit.id) },
        ...modelMenuItems(unit, clipboardType),
        ...midiMenuItems({ target: 'bypass', node: unit.id }, midiState).map((item) => ({
          ...item,
          label: item.label.replace('MIDI Learn', 'MIDI Learn On/Off'),
        })),
        { label: 'Remove', danger: true, action: () => void rig.removeGear(unit.id) },
      ],
    });
  };

  const boardDrop = {
    onDragOver: (e: React.DragEvent) => {
      if (!accepts) return;
      e.preventDefault();
      setTarget('board');
    },
    onDragLeave: (e: React.DragEvent) => {
      if (!e.currentTarget.contains(e.relatedTarget as Node)) setTarget(null);
    },
    onDrop: (e: React.DragEvent) => {
      e.preventDefault();
      dropOnBoard();
    },
  };
  // One unit's place on the board: it can be dragged to reorder, and takes gear dropped on it.
  const slot = (n: NodeInfo, i: number, className: string, children: ReactNode) => (
    <div
      key={n.id}
      className={`board-slot ${className}${target === i ? ' is-target' : ''}${drag?.kind === 'node' && drag.id === n.id ? ' is-dragging' : ''}`}
      draggable
      onPointerDownCapture={(e) => {
        fromControl.current = isControl(e.target);
      }}
      onDragStart={(e) => {
        if (fromControl.current) {
          e.preventDefault();
          return;
        }
        startDrag(e, { kind: 'node', id: n.id, category: n.category, fromZone: zone.id });
      }}
      onDragEnd={() => endDrag()}
      onDragOver={(e) => {
        if (!accepts) return;
        e.preventDefault();
        e.stopPropagation();
        setTarget(i);
      }}
      onDrop={(e) => {
        e.preventDefault();
        e.stopPropagation();
        dropOnUnit(n, i);
      }}
    >
      {children}
    </div>
  );
  const unitProps = (n: NodeInfo) => ({
    node: n,
    selected: n.id === selected.id,
    onSelect: () => rig.select({ kind: 'node', id: n.id }),
    onMenu: openMenu(n),
  });
  // A unit at full size, with its own controls: on the pedalboard, or opened from a rack.
  const fullSize = (n: NodeInfo) => {
    // A capture is the same amp head wherever it sits: its 23 controls don't fit a pedal.
    if (n.type === 'nam') return <CaptureAmp node={n} unit={unitProps(n)} />;
    if (asRack && lookFor(n.type, n.category).shape === 'rack') return <RackUnit {...unitProps(n)} />;
    return <Pedal {...unitProps(n)} />;
  };
  const contextMenu = menu && <ContextMenu x={menu.x} y={menu.y} items={menu.items} onClose={() => setMenu(null)} />;

  if (opened)
    return (
      <div className="carrier-open">
        <button type="button" className="btn btn--small btn--icon carrier-open__back" onClick={() => setEditing(null)}>
          <ChevronIcon dir="left" />
          Back to {zone.label}
        </button>
        <MidiNode id={opened.id}>{fullSize(opened)}</MidiNode>
        {contextMenu}
      </div>
    );

  if (asRack)
    return (
      <div className={`lunchbox lunchbox--fill${target === 'board' ? ' is-target' : ''}`} {...boardDrop}>
        <RackEnd zone={zone} units={units} />
        {units.map((n, i) =>
          slot(
            n,
            i,
            'module-slot',
            <>
              <div className="module-slot__bay">
                <MidiNode id={n.id}>
                  <CarrierModule {...unitProps(n)} onEdit={() => openCarrier(n)} />
                </MidiNode>
              </div>
              <ModuleStrip node={n} zone={zone} selected={n.id === selected.id} />
            </>,
          ),
        )}
        {Array.from({ length: Math.max(0, zone.capacity - units.length) }, (_, i) => (
          <EmptySlot key={`blank-${i}`} armed={accepts && !full} onPick={() => rig.select({ kind: 'zone', zone: zone.id })} />
        ))}
        {/* Closed bays past the rack's own slots; the stage shows as many as reach its edge. */}
        {Array.from({ length: SPARE_BAYS }, (_, i) => (
          <EmptySlot key={`spare-${i}`} spare />
        ))}
        {contextMenu}
      </div>
    );

  return (
    <div className={`pedalboard${target === 'board' ? ' is-target' : ''}`} {...boardDrop}>
      {units.map((n, i) => slot(n, i, '', <MidiNode id={n.id}>{fullSize(n)}</MidiNode>))}
      {contextMenu}
    </div>
  );
}

// Under each module: its power, its name, and arrows to the model before and after it in the list.
function ModuleStrip({ node, zone, selected }: { node: NodeInfo; zone: ZoneInfo; selected: boolean }) {
  const rig = useRig();
  const options = rig.gear.filter((g) => zoneAccepts(zone, g.category) && sameFamily(g, node));
  const index = options.findIndex((g) => g.type === node.type);
  const step = (d: number) => {
    if (options.length < 2 || index < 0) return;
    void rig.replaceGear(node.id, options[(index + d + options.length) % options.length]!.type);
  };
  const [menu, setMenu] = useState<{ x: number; y: number } | null>(null);
  return (
    <div className={`module-strip${selected ? ' is-selected' : ''}${node.bypass ? ' is-bypassed' : ''}`}>
      <button
        type="button"
        className="module-strip__power"
        aria-pressed={!node.bypass}
        aria-label={`${node.name} on/off`}
        title={node.bypass ? 'Bypassed. Click to switch it on' : 'On. Click to bypass'}
        onClick={() => rig.setBypass(node.id, !node.bypass)}
      >
        <PowerIcon />
      </button>
      <button
        type="button"
        className="module-strip__name"
        aria-haspopup="menu"
        title={`${node.name}. Click to choose another model for this slot`}
        onClick={(e) => {
          rig.select({ kind: 'node', id: node.id });
          const r = e.currentTarget.getBoundingClientRect();
          setMenu({ x: r.left, y: r.bottom + 4 });
        }}
      >
        {node.name}
      </button>
      {menu && <SlotMenu {...menu} zone={zone} node={node} onClose={() => setMenu(null)} />}
      <span className="module-strip__arrows">
        <button type="button" aria-label="Previous model" title="Previous model in this slot" disabled={options.length < 2} onClick={() => step(-1)}>
          <ChevronIcon dir="up" />
        </button>
        <button type="button" aria-label="Next model" title="Next model in this slot" disabled={options.length < 2} onClick={() => step(1)}>
          <ChevronIcon dir="down" />
        </button>
      </span>
    </div>
  );
}

function EmptyZone({ zone }: { zone: ZoneInfo }) {
  const rig = useRig();
  const drag = useDrag();
  const options = rig.gear.filter((g) => zoneAccepts(zone, g.category));
  const full = zone.nodes.length >= zone.capacity;
  const canTake = !!drag && drag.kind === 'gear' && zoneAccepts(zone, drag.category) && !full;
  return (
    <div
      className={`empty-zone${canTake ? ' is-target' : ''}`}
      onDragOver={(e) => {
        if (canTake) e.preventDefault();
      }}
      onDrop={(e) => {
        e.preventDefault();
        const item = currentDrag();
        if (item?.kind === 'gear' && canTake) {
          markDropped();
          void rig.addGear(zone.id, item.type);
        }
      }}
    >
      {zone.role === 'inserts' && (
        <div className="lunchbox lunchbox--empty">
          <RackEnd zone={zone} units={[]} />
          {Array.from({ length: zone.capacity }, (_, i) => (
            <div key={i} className="module-slot">
              <div className="module-slot__bay">
                <BlankPanel armed={canTake} />
              </div>
            </div>
          ))}
        </div>
      )}
      <div className="empty-zone__title">{full ? `${zone.label} is full` : `Add to ${zone.label}`}</div>
      <div className="empty-zone__hint">Drag gear here from the browser on the right, or pick one. {zone.capacity > 1 && `Holds up to ${zone.capacity}.`}</div>
      {!full && (
        <div className="empty-zone__grid">
          {options.slice(0, 24).map((g) => (
            <button key={g.type} type="button" className="btn" title={g.description || `Add ${g.name}`} onClick={() => void rig.addGear(zone.id, g.type)}>
              {g.name}
            </button>
          ))}
        </div>
      )}
    </div>
  );
}

function IoPanel({ which }: { which: 'input' | 'output' }) {
  const rig = useRig();
  const id = which === 'input' ? 'global.inputTrim' : 'global.outputLevel';
  const g = rig.rig?.globals.find((x) => x.id === id);
  if (!g) return null;
  return (
    <div className="io-panel">
      <Knob
        param={{ ...g, kind: 'continuous', skew: 0 }}
        onChange={(v) => rig.setGlobal(g.id, v)}
        onGesture={(b) => rig.gesture(g.id, b)}
        look="flat"
        size={110}
      />
      <Meter which={which === 'input' ? 'in' : 'out'} vertical />
      <div className="io-panel__info">
        {which === 'input' ? 'Input trim sets the level going into the rig.' : 'Output level sets the master volume.'}
        {which === 'output' && rig.rig && rig.rig.latency > 0 && <div>Latency: {rig.rig.latency} samples</div>}
      </div>
    </div>
  );
}
