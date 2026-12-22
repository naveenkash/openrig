import { useEffect } from 'react';
import { paint, type Wall } from './engine/live';
import { startRide } from './engine/ride';
import { Amps, AmpWall, useAmps, WALL } from './sections/Amps';
import { Captures, Details, Download, Footer } from './sections/End';
import { Follow, Hero } from './sections/Hero';
import { Listen } from './sections/Listen';
import { Nav } from './sections/Nav';
import { Cabs, Pedals, Rack } from './sections/Shelves';
import { Stops } from './sections/Stops';
import { Windows } from './sections/Windows';

// The colour behind each section, in order. They sit behind the sand and the
// cable, and the sections in front, so they are drawn on their own.
const BEFORE_AMPS: Wall[] = ['red', 'red', 'yellow', 'blue', 'red', 'mint', 'violet', 'ink', 'mint'];
const AFTER_AMPS: Wall[] = ['silver', 'silver', 'ink', 'violet', 'silver', 'yellow'];
const plain = (wall: Wall, i: number) => <div key={i} className={WALL} style={{ background: paint(wall) }} />;

export function App() {
  const amps = useAmps();
  useEffect(startRide, []);
  return (
    <>
      <a className="fixed top-8 left-8 z-60 transform-[translateY(-90px)] bg-ink px-16 py-12 text-bone focus:transform-none" href="#main">
        Skip to content
      </a>
      <Nav />
      <main id="main" className="ride:relative ride:bg-[var(--wall-red)]">
        <div className="pin ride:sticky ride:top-0 ride:h-dvh ride:overflow-clip ride:bg-ink ride:[touch-action:pan-y_pinch-zoom]">
          <div className="walls hidden ride:absolute ride:inset-0 ride:block" aria-hidden="true">
            {BEFORE_AMPS.map(plain)}
            <AmpWall show={amps} />
            {AFTER_AMPS.map(plain)}
          </div>
          <canvas className="sand pointer-events-none absolute inset-0 h-full w-full ride:[animation:show_1.6s_0.5s_var(--out)_backwards]" aria-hidden="true" />
          <canvas className="cable pointer-events-none absolute bottom-0 left-0 hidden h-[72%] w-full max-lg:h-[90%] ride:block" aria-hidden="true" />
          <Hero />
          <Follow />
          <Stops />
          <Windows />
          <Listen />
          <Amps show={amps} />
          <Pedals />
          <Cabs />
          <Rack />
          <Captures />
          <Details />
          <Download />
        </div>
      </main>
      <Footer />
    </>
  );
}
