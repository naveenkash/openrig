// The Gear View (top half of the reference app's split screen): the selected item,
// large. Stomps show the whole pedalboard of their zone; racks show the
// rack they sit in; amps and cabs fill the stage. A unit that shows only its
// picture there opens over it for editing.
import { useCallback, useContext, useEffect, useRef, useState, type ReactNode } from 'react';
import type { NodeInfo, ZoneInfo } from '../bridge/types';
import { CaptureAmp } from '../gear/AmpHead';
import { GearFace } from '../gear/Cabinet';
import { Pedal } from '../gear/Pedal';
import { BlankPanel, CarrierModule, OpenBay, RackEnd } from '../gear/ModuleRack';
import { picturesOf } from '../gear/pictures';
import { isRackUnit, RackModule } from '../gear/RackModule';
import { RackPedal } from '../gear/RackPedal';
import { zoneAccepts } from '../bridge/slots';
import { currentDrag, endDrag, markDropped, startDrag, useDrag } from '../state/dnd';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { MidiNode } from '../components/MidiLearn';
import { useWhenLoaded } from '../components/pictures';
import { dropAt, dropInto, landing, type Drop } from '../state/drop';
import { useRig } from '../state/rig';
import { EditOverlay } from './EditOverlay';
import { MixerView } from './MixerView';
import { SlotMenu } from './SlotMenu';
import { TunerView } from './TunerView';
import { GearHeader } from './GearHeader';
import { EmptyZone, IoPanel } from './GearPanels';
import { ModuleStrip } from './ModuleStrip';
import { Stage, StageContext } from './GearStage';
import { useUnitMenu } from './useUnitMenu';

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
  let pictures: string[] = [];
  let strips: ReactNode = null; // a rack's or pedalboard's bar, in place of the header
  let title = '';
  if (sel.kind === 'node') {
    const node = rig.node(sel.id);
    const zone = rig.rig.zones.find((z) => z.nodes.includes(sel.id));
    if (node && zone) {
      title = node.name;
      const units = zone.role === 'stomps' || zone.role === 'inserts' ? unitsOf(rig, zone) : [];
      pictures = [node, ...units].flatMap(picturesOf);
      if (units.length > 0) strips = units.map((n) => <ModuleStrip key={n.id} node={n} zone={zone} selected={n.id === node.id} />);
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
      <Shown gear={{ content, strips, title }} pictures={pictures} />
    </div>
  );
}

// Leaves the gear that was there on the stage until the pictures of what comes next are loaded.
function Shown({ gear, pictures }: { gear: { content: ReactNode; strips: ReactNode; title: string }; pictures: string[] }) {
  const { content, strips, title } = useWhenLoaded(gear, pictures);
  return (
    <>
      <Stage strips={strips}>{content}</Stage>
      {!strips && <GearHeader title={title} />}
    </>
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
  const menu = useMenuOnRightClick(node);
  return (
    <div
      onContextMenu={menu.open}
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
      {menu.element}
    </div>
  );
}

// Right-click anywhere on a unit for its menu, except on a control that has one of its own.
function useMenuOnRightClick(node: NodeInfo) {
  const unitMenu = useUnitMenu();
  const [at, setAt] = useState<{ x: number; y: number } | null>(null);
  return {
    open: (e: React.MouseEvent) => {
      if (e.defaultPrevented) return;
      e.preventDefault();
      setAt({ x: e.clientX, y: e.clientY });
    },
    element: at && <ContextMenu {...at} items={unitMenu(node)} onClose={() => setAt(null)} />,
  };
}

// Controls inside a unit take the pointer, so dragging starts only from the
// unit's body.
const isControl = (t: EventTarget | null) =>
  t instanceof Element && !!t.closest('.knob__dial, button, input, select, .choice, [role="switch"], [role="slider"]');

// Enough blank panels to carry a rack to the edge of the widest stage.
const SPARE_BAYS = 12;

// The rack's empty slots, then closed bays past its last one: as many as reach the stage's edge.
function FreeBays({ taken, capacity, armed, onPick }: { taken: number; capacity: number; armed: boolean; onPick: (at: { x: number; y: number }) => void }) {
  return (
    <>
      {Array.from({ length: Math.max(0, capacity - taken) }, (_, i) => (
        <div key={`open-${i}`} className="module-slot module-slot--open">
          <div className="module-slot__bay">
            <OpenBay slot={taken + i + 1} armed={armed} onPick={onPick} />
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
    </>
  );
}

// The Stomp View and rack: every unit of a zone side by side. Drag units to
// reorder, drop gear on a unit to replace it or between two to add it there,
// and open a unit's menu from its name or with a right-click.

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
  const [target, setTarget] = useState<Drop | null>(null);
  const [menu, setMenu] = useState<{ x: number; y: number; items: MenuItem[] } | null>(null);
  const [picking, setPicking] = useState<{ x: number; y: number } | null>(null);
  const stage = useContext(StageContext);
  const fromControl = useRef(false);
  const unitMenu = useUnitMenu();
  const can = landing(zone, drag);
  const inSlot = editing?.zone === zone.id ? units[editing.index] : undefined;
  const opened = inSlot && inSlot.id === selected?.id ? inSlot : undefined;
  const close = useCallback(() => onEditing(null), [onEditing]);
  const open = (n: NodeInfo) => {
    // It stays open while it is the selected unit, so select it as well.
    rig.select({ kind: 'node', id: n.id });
    onEditing({ zone: zone.id, index: zone.nodes.indexOf(n.id) });
  };

  const openMenu = (unit: NodeInfo) => (e: React.MouseEvent) => {
    const r = (e.currentTarget as HTMLElement).getBoundingClientRect();
    setMenu({ x: r.left, y: r.bottom + 4, items: unitMenu(unit) });
  };

  const dropSpot = (e: React.DragEvent) => {
    // Nothing goes past a rack's own slots.
    if ((e.target as Element).closest('.module-slot--spare')) return null;
    return dropAt(
      [...e.currentTarget.querySelectorAll('.board-slot')].map((el) => el.getBoundingClientRect()),
      e.clientX,
      can,
    );
  };
  const boardDrop = {
    onDragOver: (e: React.DragEvent) => {
      const next = dropSpot(e);
      setTarget((was) => (was?.on === next?.on && was?.index === next?.index ? was : next));
      if (next) e.preventDefault();
    },
    onDragLeave: (e: React.DragEvent) => {
      if (!e.currentTarget.contains(e.relatedTarget as Node)) setTarget(null);
    },
    onDrop: (e: React.DragEvent) => {
      e.preventDefault();
      const at = dropSpot(e);
      setTarget(null);
      if (!drag || !at) return;
      markDropped();
      dropInto(rig, zone, drag, at);
    },
  };
  const markOf = (i: number) => {
    if (target?.on === 'unit') return target.index === i ? ' is-target' : '';
    if (target?.index === i) return ' is-before';
    return target && target.index === units.length && i === units.length - 1 ? ' is-after' : '';
  };
  // One unit's place on the board: it can be dragged to reorder, and takes gear dropped on it.
  const slot = (n: NodeInfo, i: number, className: string, children: ReactNode) => (
    <div
      key={n.id}
      className={`board-slot ${className}${markOf(i)}${n.id === selected?.id ? ' is-chosen' : ''}${drag?.kind === 'node' && drag.id === n.id ? ' is-dragging' : ''}`}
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
      onContextMenu={(e) => {
        if (e.defaultPrevented) return;
        e.preventDefault();
        rig.select({ kind: 'node', id: n.id });
        setMenu({ x: e.clientX, y: e.clientY, items: unitMenu(n) });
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
              <div className="module-slot__bay">
                <MidiNode id={n.id}>{isRackUnit(n) ? <RackModule {...unitProps(n)} /> : <CarrierModule {...unitProps(n)} onEdit={() => open(n)} />}</MidiNode>
              </div>,
            ),
          )}
          <FreeBays taken={units.length} capacity={zone.capacity} armed={can.insert} onPick={setPicking} />
        </div>
        {over}
      </>
    );

  return (
    <>
      <div key="board" className="pedalboard" inert={!!opened} {...boardDrop}>
        <div className="pedalboard__row">
          {units.map((n, i) =>
            slot(
              n,
              i,
              'pedal-slot',
              <MidiNode id={n.id}>
                {isRackUnit(n) ? <RackPedal {...unitProps(n)} onEdit={() => open(n)} editing={n.id === opened?.id} /> : faceplate(n)}
              </MidiNode>,
            ),
          )}
        </div>
      </div>
      {over}
    </>
  );
}
