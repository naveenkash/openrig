// The standalone app is listening to the computer's own microphone while an audio interface is connected: says so, and offers to use it.
import { useEffect, useState } from 'react';
import { backend } from '../bridge/backend';
import { useRig } from '../state/rig';
import { btnClass } from '../ui/classes';
import type { AudioState } from './AudioSettings';

export function InterfaceNotice() {
  const isStandalone = useRig().rig?.isStandalone ?? false;
  const [audio, setAudio] = useState<AudioState | null>(null);
  const [dismissed, setDismissed] = useState('');

  useEffect(() => {
    if (!isStandalone) return;
    let live = true;
    // Devices come and go while the app is open.
    const read = () => void backend.invoke('getAudio').then((r) => live && r.audio && setAudio(r.audio as AudioState));
    read();
    const timer = setInterval(read, 3000);
    return () => {
      live = false;
      clearInterval(timer);
    };
  }, [isStandalone]);

  const found = audio?.unusedInterface;
  if (!found || found === dismissed) return null;
  const use = () => void backend.invoke('setAudio', { input: found }).then((r) => r.audio && setAudio(r.audio as AudioState));
  return (
    <div
      className="fixed left-[50%] bottom-64 z-190 [transform:translateX(-50%)] flex items-center gap-12 max-w-[calc(100vw-32px)] py-8 pr-10 pl-16 rounded-[10px] text-[12.5px] text-[#eae4d6] bg-[rgba(28,29,33,0.98)] [box-shadow:0_0_0_1px_#000,inset_0_1px_0_rgba(255,255,255,0.08),0_14px_30px_rgba(0,0,0,0.55)] [animation:rise-in_0.2s_var(--ease-out)]"
      role="status"
    >
      <span className="leading-[1.45] text-pretty">
        {audio.error || (
          <>
            <b className="text-[#f7d27a]">{found}</b> is connected, but OpenRig is listening to {audio.input}.
          </>
        )}
      </span>
      <button type="button" className={`${btnClass} is-small is-accent flex-none`} onClick={use}>
        Use {found}
      </button>
      <button type="button" className={`${btnClass} is-small flex-none`} onClick={() => setDismissed(found)}>
        Not now
      </button>
    </div>
  );
}
