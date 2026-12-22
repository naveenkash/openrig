// The Gear View (top half of the reference app's split screen): the selected item,
// large. Stomps show the whole pedalboard of their zone; racks show the
// rack they sit in; amps and cabs fill the stage. A unit that shows only its
// picture there opens over it for editing.
import { btnClass, iconBtnClass } from '../ui/classes';
import { ChevronIcon, LinkIcon, PowerIcon, ResetIcon, SlidersIcon } from '../components/icons';
import { createContext, useCallback, useContext, useEffect, useLayoutEffect, useRef, useState, type ReactNode } from 'react';
import type { GearInfo, NodeInfo, ZoneInfo } from '../bridge/types';
import { Knob } from '../components/Knob';
import { CaptureAmp } from '../gear/AmpHead';
import { GearFace } from '../gear/Cabinet';
import { Pedal } from '../gear/Pedal';
import { BlankPanel, CarrierModule, OpenBay, RackEnd } from '../gear/ModuleRack';
import { isRackUnit, RackModule } from '../gear/RackModule';
import { RackPedal } from '../gear/RackPedal';
import { zoneAccepts } from '../bridge/slots';
import { currentDrag, endDrag, markDropped, startDrag, useDrag } from '../state/dnd';
import { modelMenuItems, useModelClipboard } from '../components/ModelMenu';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { useSetting } from '../state/settings';
import { MidiNode, midiMenuItems } from '../components/MidiLearn';
import { useMidi } from '../state/midi';
import { useRig } from '../state/rig';
import { Meter } from './BottomBar';
import { EditOverlay } from './EditOverlay';
import { MixerView } from './MixerView';
import { SlotMenu } from './SlotMenu';
import { TunerView } from './TunerView';
import { Dropdown } from '../components/Dropdown';

// The slot whose unit is open for editing. A slot and not a unit, so that
// stepping to the next model leaves it open on that one.
interface Slot {
  zone: string;
  index: number;
}

export function GearView() {
  const rig = useRig();
  const [editing, setEditing] = useState<Slot | null>(null);
  // It closes when anything else is selected.
  useEffect(() => {
    if (!editing || !rig.rig) return;
    const sel = rig.selection;
    if (sel.kind === 'node') {
      const zone = rig.rig.zones.find((z) => z.nodes.includes(sel.id));
      if (!zone) return; // just added: the engine's next picture of the rig will have it
      if (zone.id === editing.zone && zone.nodes[editing.index] === sel.id) return;
    }
    setEditing(null);
  }, [editing, rig.rig, rig.selection]);
  if (!rig.rig) return <div className="gear-view [grid-column:1] [grid-row:2]" />;
  const sel = rig.selection;

  let content: ReactNode = null;
  let title = '';
  if (sel.kind === 'node') {
    const node = rig.node(sel.id);
    const zone = rig.rig.zones.find((z) => z.nodes.includes(sel.id));
    if (node && zone) {
      title = node.name;
      content = <NodeStage node={node} zone={zone} editing={editing} onEditing={setEditing} />;
    }
  } else if (sel.kind === 'zone') {
    const zone = rig.rig.zones.find((z) => z.id === sel.zone);
    if (zone) {
      title = zone.label;
      // An empty rack is still a rack, its bays open; anywhere else shows what can go in.
      content =
        zone.role === 'inserts' ? <Board zone={zone} units={unitsOf(rig, zone)} asRack editing={null} onEditing={setEditing} /> : <EmptyZone zone={zone} />;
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
    <div className="gear-view [grid-column:1] [grid-row:2]">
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
    <div className="gear-header [background-color:var(--frame-1)] [background-image:linear-gradient(rgba(255,255,255,0.035),rgba(0,0,0,0.18))]">
      {node && options.length > 1 ? (
        <>
          <button type="button" className={iconBtnClass} aria-label="Previous model" title="Previous model in this slot" onClick={() => step(-1)}>
            <ChevronIcon dir="left" />
          </button>
          <Dropdown
            className="gear-header__select gearHeaderSelect"
            aria-label="Model"
            value={node.type}
            onChange={(e) => void rig.replaceGear(node.id, e.target.value)}
          >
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
          <button type="button" className={iconBtnClass} aria-label="Next model" title="Next model in this slot" onClick={() => step(1)}>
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
            <span className="self-center text-[11.5px] font-semibold text-[#f7d27a] whitespace-nowrap" title="Preferences › Bypass all cabs is on">
              All cabs bypassed
            </span>
          )}
          {(node.category === 'amp' || node.category === 'cab') && (
            <button
              type="button"
              className={`${btnClass} is-small is-icon ${cabLink ? 'is-on' : ''}`}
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
            className={`${btnClass} is-small is-icon`}
            title="Reset: put every control on this unit back to its default"
            onClick={() => rig.resetNode(node.id)}
          >
            <ResetIcon />
            Reset
          </button>
          <button
            type="button"
            className={`${btnClass} is-small is-icon ${node.bypass ? '' : 'is-on'}`}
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
        className={`${btnClass} is-small is-icon`}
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
      className={`${btnClass} is-small is-icon`}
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
  scene: 'room' | 'rack' | 'board';
}
const FLOOR = 0.11;

// Gear stands on the floor: its base sits FLOOR of the way up from the
// bottom, and it scales to fit the space above that.
function standOnFloor(stage: HTMLElement, content: HTMLElement): Placement | null {
  const w = content.scrollWidth;
  const h = content.scrollHeight;
  if (!w || !h) return null;
  const scale = Math.min((stage.clientWidth - 40) / w, (stage.clientHeight * (1 - FLOOR) - 28) / h, 1.6);
  return { scale: Math.max(0.4, scale), bottom: `${FLOOR * 100}%`, scene: 'room' };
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
  return { scale, bottom: `${(stage.clientHeight - height * scale) / 2}px`, scene: 'rack' };
}

// Pedals stand on the floor, seen from above, and the floor is the whole
// stage: the board is scaled to fit its row of pedals and stretched to the
// stage's edges, so gear can be dropped anywhere on it.
function fillWithBoard(stage: HTMLElement, board: HTMLElement): Placement | null {
  const row = board.querySelector<HTMLElement>('.pedalboard__row');
  if (!row?.offsetWidth || !row.offsetHeight) return null;
  const scale = Math.min(stage.clientWidth / row.offsetWidth, stage.clientHeight / row.offsetHeight, 1.6);
  board.style.width = `${stage.clientWidth / scale}px`;
  board.style.height = `${stage.clientHeight / scale}px`;
  return { scale, bottom: '0px', scene: 'board' };
}

// The stage's own element, for what is drawn over the whole of it.
const StageContext = createContext<HTMLElement | null>(null);

// Scales its content to fit, so faceplates keep their proportions in any
// window size. The placement is written straight to the elements: it is
// measured from them, and a rack's width has to change in the same step
// as its scale.
function Stage({ children }: { children: ReactNode }) {
  const outer = useRef<HTMLDivElement>(null);
  const [element, setElement] = useState<HTMLElement | null>(null);
  useLayoutEffect(() => setElement(outer.current), []);
  const inner = useRef<HTMLDivElement>(null);
  const fit = useCallback(() => {
    const stage = outer.current;
    const content = inner.current;
    if (!stage || !content) return;
    const rack = content.querySelector<HTMLElement>('.lunchbox--fill');
    const board = content.querySelector<HTMLElement>('.pedalboard');
    const placed = rack ? fillWithRack(stage, rack) : board ? fillWithBoard(stage, board) : standOnFloor(stage, content);
    if (!placed) return;
    stage.dataset.scene = placed.scene;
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
        <StageContext.Provider value={element}>{children}</StageContext.Provider>
      </div>
    </div>
  );
}

const unitsOf = (rig: ReturnType<typeof useRig>, zone: ZoneInfo) => zone.nodes.map((id) => rig.node(id)).filter((n): n is NodeInfo => !!n);

interface EditingProps {
  editing: Slot | null;
  onEditing: (slot: Slot | null) => void;
}

function NodeStage({ node, zone, ...editing }: { node: NodeInfo; zone: ZoneInfo } & EditingProps) {
  const rig = useRig();
  // Stomps stand on a pedalboard. The FX loop, rack, DI and master slots are a module rack.
  if (zone.role === 'stomps' || zone.role === 'inserts')
    return <Board selected={node} zone={zone} units={unitsOf(rig, zone)} asRack={zone.role === 'inserts'} {...editing} />;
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
// Enough blank panels to carry a rack to the edge of the widest stage.
const SPARE_BAYS = 12;

function Board({
  selected,
  zone,
  units,
  asRack,
  editing,
  onEditing,
}: { selected?: NodeInfo; zone: ZoneInfo; units: NodeInfo[]; asRack: boolean } & EditingProps) {
  const rig = useRig();
  const drag = useDrag();
  const [target, setTarget] = useState<number | 'board' | null>(null);
  const [menu, setMenu] = useState<{ x: number; y: number; items: MenuItem[] } | null>(null);
  const [picking, setPicking] = useState<{ x: number; y: number } | null>(null);
  const stage = useContext(StageContext);
  const fromControl = useRef(false);
  const midiState = useMidi();
  const full = zone.nodes.length >= zone.capacity;
  const accepts = !!drag && zoneAccepts(zone, drag.category);
  const inSlot = editing?.zone === zone.id ? units[editing.index] : undefined;
  const opened = inSlot && inSlot.id === selected?.id ? inSlot : undefined;
  const close = useCallback(() => onEditing(null), [onEditing]);
  const open = (n: NodeInfo) => {
    // It stays open while it is the selected unit, so select it as well.
    rig.select({ kind: 'node', id: n.id });
    onEditing({ zone: zone.id, index: zone.nodes.indexOf(n.id) });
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
      // Nothing goes past a rack's own slots, or in a full board.
      const canLand = accepts && (!full || (drag?.kind === 'node' && drag.fromZone === zone.id));
      if (!canLand || (e.target as Element).closest('.module-slot--spare')) return setTarget(null);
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
    selected: n.id === selected?.id,
    onSelect: () => rig.select({ kind: 'node', id: n.id }),
    onMenu: openMenu(n),
  });
  // A unit with its own controls: standing on the pedalboard, or opened for editing.
  const faceplate = (n: NodeInfo) => {
    // A capture is the same amp head wherever it sits: its 23 controls don't fit a pedal.
    if (n.type === 'nam') return <CaptureAmp node={n} unit={unitProps(n)} />;
    return isRackUnit(n) ? <RackModule {...unitProps(n)} /> : <Pedal {...unitProps(n)} />;
  };
  const strip = (n: NodeInfo) => <ModuleStrip node={n} zone={zone} selected={n.id === selected?.id} />;
  const over = (
    <>
      {opened && stage && (
        <EditOverlay stage={stage} label={`Edit ${opened.name}`} onClose={close}>
          <MidiNode id={opened.id}>{faceplate(opened)}</MidiNode>
        </EditOverlay>
      )}
      {menu && <ContextMenu x={menu.x} y={menu.y} items={menu.items} onClose={() => setMenu(null)} />}
      {picking && <SlotMenu {...picking} zone={zone} onClose={() => setPicking(null)} />}
    </>
  );

  // The keys keep the two apart: the stage sets sizes on these elements, which must not pass from one to the other.
  if (asRack)
    return (
      <>
        <div key="rack" className="lunchbox lunchbox--fill" inert={!!opened} {...boardDrop}>
          <RackEnd zone={zone} units={units} />
          {units.map((n, i) =>
            slot(
              n,
              i,
              'module-slot',
              <>
                <div className="module-slot__bay">
                  <MidiNode id={n.id}>{isRackUnit(n) ? <RackModule {...unitProps(n)} /> : <CarrierModule {...unitProps(n)} onEdit={() => open(n)} />}</MidiNode>
                </div>
                {strip(n)}
              </>,
            ),
          )}
          {/* The rack's empty slots, then closed bays past its last one: as many as reach the stage's edge. */}
          {Array.from({ length: Math.max(0, zone.capacity - units.length) }, (_, i) => (
            <div key={`open-${i}`} className="module-slot module-slot--open">
              <div className="module-slot__bay">
                <OpenBay slot={units.length + i + 1} armed={accepts && !full} onPick={setPicking} />
              </div>
            </div>
          ))}
          {Array.from({ length: SPARE_BAYS }, (_, i) => (
            <div key={`spare-${i}`} className="module-slot module-slot--spare" aria-hidden="true">
              <div className="module-slot__bay">
                <BlankPanel />
              </div>
            </div>
          ))}
        </div>
        {over}
      </>
    );

  return (
    <>
      <div key="board" className={`pedalboard${target === 'board' ? ' is-target' : ''}`} inert={!!opened} {...boardDrop}>
        <div className="pedalboard__row">
          {units.map((n, i) =>
            slot(
              n,
              i,
              'pedal-slot',
              <>
                <MidiNode id={n.id}>
                  {isRackUnit(n) ? <RackPedal {...unitProps(n)} onEdit={() => open(n)} editing={n.id === opened?.id} /> : faceplate(n)}
                </MidiNode>
                {strip(n)}
              </>,
            ),
          )}
        </div>
      </div>
      {over}
    </>
  );
}

// Under each unit in a rack or on the pedalboard: its power, its name, and arrows to the model before and after it in the list.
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
      className={`w-660 p-30 [border:1px_dashed_rgba(255,255,255,0.22)] rounded-[12px] text-center bg-[rgba(12,12,14,0.78)] [backdrop-filter:blur(6px)] [box-shadow:0_24px_40px_rgba(0,0,0,0.55)] [transition:border-color_0.15s,background-color_0.15s] [&.is-target]:border-path [&.is-target]:[background:rgba(40,32,12,0.8)] ${canTake ? 'is-target' : ''}`}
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
      <div className="font-display text-[24px] font-bold tracking-[0.04em]">{full ? `${zone.label} is full` : `Add to ${zone.label}`}</div>
      <div className="text-muted mx-0 mt-6 mb-18 text-pretty">
        Drag gear here from the browser on the right, or pick one. {zone.capacity > 1 && `Holds up to ${zone.capacity}.`}
      </div>
      {!full && (
        <div className="flex flex-wrap gap-6 justify-center">
          {options.slice(0, 24).map((g) => (
            <button key={g.type} type="button" className={btnClass} title={g.description || `Add ${g.name}`} onClick={() => void rig.addGear(zone.id, g.type)}>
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
    <div className="flex gap-30 items-center py-30 px-40 rounded-[12px] relative bg-[#1c1d21] [background-image:linear-gradient(#2a2c31,#17181b),var(--tex-brushed)] [background-size:auto,512px_128px] [background-blend-mode:soft-light] [box-shadow:0_30px_45px_rgba(0,0,0,0.7),inset_0_1px_0_rgba(255,255,255,0.14),0_0_0_1px_#000]">
      <Knob
        param={{ ...g, kind: 'continuous', skew: 0 }}
        onChange={(v) => rig.setGlobal(g.id, v)}
        onGesture={(b) => rig.gesture(g.id, b)}
        look="flat"
        size={110}
      />
      <Meter which={which === 'input' ? 'in' : 'out'} vertical />
      <div className="text-muted max-w-220 leading-[1.5] text-pretty">
        {which === 'input' ? 'Input trim sets the level going into the rig.' : 'Output level sets the master volume.'}
        {which === 'output' && rig.rig && rig.rig.latency > 0 && <div>Latency: {rig.rig.latency} samples</div>}
      </div>
    </div>
  );
}
