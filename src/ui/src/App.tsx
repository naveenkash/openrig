// Main window, laid out like the reference app: Top Bar, Gear View, Chain View
// and Bottom Bar on the left, the Gear Selector down the right side. The
// Preset Browser opens over the middle of the window.
import { useCallback, useEffect, useState } from 'react';
import { loadPicture, loadSharedPictures } from './components/pictures';
import { Tooltips } from './components/Tooltips';
import { useMode } from './state/mode';
import { useRecorder } from './state/recorder';
import { LooperView } from './views/LooperView';
import { ModelPresetsDialog } from './components/ModelMenu';
import { LiveView } from './views/LiveView';
import { RecorderView } from './views/RecorderView';
import { MidiLearnBanner } from './components/MidiLearn';
import { ImportReportDialog } from './views/ImportReportDialog';
import { BottomBar } from './views/BottomBar';
import { ChainView } from './views/ChainView';
import { GearSelector } from './views/GearSelector';
import { GearView } from './views/GearView';
import { PresetBrowser } from './views/PresetBrowser';
import { TopBar } from './views/TopBar';
import { useRig } from './state/rig';
import { usePresetList } from './state/usePresetList';

export function App() {
  const rig = useRig();
  const presets = usePresetList(rig.presetsVersion);
  const [browserOpen, setBrowserOpen] = useState(false);
  const mode = useMode();
  const { tracksOpen } = useRecorder();
  // The small pictures are in the chain and the browser at once, so they are all loaded ahead.
  useEffect(() => {
    if (rig.gear.length === 0) return;
    loadSharedPictures();
    rig.gear.forEach((g) => void loadPicture(`${g.type}.small`));
  }, [rig.gear]);
  const closeBrowser = useCallback(() => setBrowserOpen(false), []);
  return (
    <div className="grid grid-cols-[minmax(0,1fr)_256px] grid-rows-[46px_minmax(0,1fr)_auto_auto] h-[100vh] [background:var(--bg)]">
      <Tooltips />
      <TopBar list={presets} browserOpen={browserOpen} onToggleBrowser={() => setBrowserOpen((o) => !o)} />
      {rig.rig ? (
        <>
          {mode === 'live' ? (
            <LiveView />
          ) : (
            <>
              <GearView />
              {mode === 'looper' ? <LooperView /> : mode === 'recorder' && tracksOpen ? <RecorderView /> : <ChainView />}
              <GearSelector />
            </>
          )}
          {browserOpen && <PresetBrowser list={presets} onClose={closeBrowser} />}
        </>
      ) : (
        <div className="[grid-column:1_/_-1] [grid-row:2_/_4] grid place-items-center text-muted">Connecting to the audio engine…</div>
      )}
      <BottomBar />
      <MidiLearnBanner />
      <ModelPresetsDialog />
      <ImportReportDialog />
    </div>
  );
}
