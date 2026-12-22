// The preset list from the backend, refetched when RigApi.presetsVersion
// changes (a save, a delete, an import or a load).
import { useEffect, useState } from 'react';
import { backend } from '../bridge/backend';
import type { PresetSummary, TagVocabulary } from '../bridge/types';

export interface PresetList {
  presets: PresetSummary[];
  vocabulary: TagVocabulary;
}

const empty: PresetList = { presets: [], vocabulary: { instrument: [], style: [], character: [] } };

// Fetches the list, again whenever `version` changes (see RigApi.presetsVersion).
export function usePresetList(version: number): PresetList {
  const [list, setList] = useState<PresetList>(empty);
  useEffect(() => {
    let alive = true;
    void backend.invoke('listPresets').then((r) => {
      if (!alive || !r.ok) return;
      setList({
        presets: (r.presets as PresetSummary[] | undefined) ?? [],
        vocabulary: (r.vocabulary as TagVocabulary | undefined) ?? empty.vocabulary,
      });
    });
    return () => {
      alive = false;
    };
  }, [version]);
  return list;
}
