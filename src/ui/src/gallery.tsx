// Development only (gallery.html): every piece of gear at its true size, with
// the mock engine. The gear artwork is measured from it and checked on it
// (tools/gearart). `?only=amp` shows one shape, `?type=amp.redline` one unit.
import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import { freshNode, Faceplate } from './gear/GearPicture';
import { lookFor } from './gear/looks';
import { RigProvider, useRig } from './state/rig';
import './setup';

const query = new URLSearchParams(window.location.search);

function Gallery() {
  const { gear } = useRig();
  const only = query.get('only');
  const type = query.get('type');
  const shown = gear.filter((g) => (!type || g.type === type) && (!only || lookFor(g.type, g.category).shape === only));
  return (
    <div className="flex flex-wrap items-start gap-60 p-60">
      {shown.map((g) => (
        <div key={g.type} data-gear={g.type}>
          <Faceplate node={freshNode(g)} />
        </div>
      ))}
    </div>
  );
}

createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <RigProvider>
      <Gallery />
    </RigProvider>
  </StrictMode>,
);
