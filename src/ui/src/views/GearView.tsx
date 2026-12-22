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
import { isRackUnit, RackModule } from '../gear/RackModule';
import { RackPedal } from '../gear/RackPedal';
import { zoneAccepts } from '../bridge/slots';
import { currentDrag, endDrag, markDropped, startDrag, useDrag } from '../state/dnd';
import { modelMenuItems, useModelClipboard } from '../components/ModelMenu';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { MidiNode, midiMenuItems } from '../components/MidiLearn';
import { useMidi } from '../state/midi';
import { useRig } from '../state/rig';
import { EditOverlay } from './EditOverlay';
import { MixerView } from './MixerView';
import { SlotMenu } from './SlotMenu';
import { TunerView } from './TunerView';
import { GearHeader } from './GearHeader';
import { EmptyZone, IoPanel } from './GearPanels';
import { ModuleStrip } from './ModuleStrip';
import { Stage, StageContext } from './GearStage';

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
