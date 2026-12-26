// Main window, laid out like the reference app: Top Bar, Gear View, Chain View
// and Bottom Bar on the left, the Gear Selector down the right side. The
// Preset Browser opens over the middle of the window.
import { useCallback, useEffect, useState } from 'react';
import { hideLoadingScreen, loadPicture, loadSharedPictures } from './components/pictures';
import { picturesOf, sharedParts } from './gear/pictures';
import { Tooltips } from './components/Tooltips';
import { useMode } from './state/mode';
import { useRecorder } from './state/recorder';
import { LooperView } from './views/LooperView';
import { ModelPresetsDialog } from './components/ModelMenu';
import { LiveView } from './views/LiveView';
import { RecorderView } from './views/RecorderView';
import { MidiLearnBanner } from './components/MidiLearn';
import { InterfaceNotice } from './views/InterfaceNotice';
import { ImportReportDialog } from './views/ImportReportDialog';
import { ToneMatchDialog } from './views/ToneMatchDialog';
import { BottomBar } from './views/BottomBar';
import { ChainView } from './views/ChainView';
import { GearSelector } from './views/GearSelector';
import { GearView } from './views/GearView';
import { PresetBrowser } from './views/PresetBrowser';
import { ScopePanel } from './views/ScopePanel';
import { TopBar } from './views/TopBar';
import { useRig } from './state/rig';
import { usePresetList } from './state/usePresetList';

export function App() {
  const rig = useRig();
  const presets = usePresetList(rig.presetsVersion);
  const [browserOpen, setBrowserOpen] = useState(false);
  const mode = useMode();
  const { tracksOpen } = useRecorder();
  // The loading screen stays until the first view can be drawn whole. The small pictures are in the chain and the browser at once, so they are all loaded ahead.
  const isReady = rig.rig !== null && rig.gear.length > 0;
  useEffect(() => {
    if (!isReady) return;
    const first = Object.values(rig.rig!.nodes).flatMap(picturesOf);
    const small = rig.gear.map((g) => `${g.type}.small`);
    void Promise.all([loadSharedPictures(sharedParts), ...[...first, ...small].map(loadPicture)]).then(hideLoadingScreen);
    // Only once: gear changed later loads its own (useWhenLoaded).
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [isReady]);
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
      <ScopePanel />
      <MidiLearnBanner />
      <InterfaceNotice />
      <ModelPresetsDialog />
      <ImportReportDialog />
      <ToneMatchDialog />
    </div>
  );
}
