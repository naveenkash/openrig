// Pictures loaded ahead of being shown, so that gear changes in one step
// and never stands on the stage without its picture.
import { useEffect, useReducer, useRef } from 'react';
import { artUrl } from './art';

interface Picture {
  image: HTMLImageElement; // held, so that the web view keeps the picture
  loaded: boolean;
  wait: Promise<void>;
}
const pictures = new Map<string, Picture>();

export function loadPicture(name: string): Promise<void> {
  const known = pictures.get(name);
  if (known) return known.wait;
  const image = new Image();
  const picture: Picture = {
    image,
    loaded: false,
    // One that can't be loaded must not hold up the gear.
    wait: new Promise((resolve) => {
      image.onload = image.onerror = () => {
        picture.loaded = true;
        resolve();
      };
    }),
  };
  pictures.set(name, picture);
  image.src = artUrl(name);
  return picture.wait;
}

// The parts every piece of gear shares: a rack's blank panel, carrier and empty bay, and whatever pictures the styles name.
export function loadSharedPictures(): Promise<unknown> {
  const names = new Set(['plate', 'box', 'bay']);
  for (const sheet of document.styleSheets)
    for (const rule of sheet.cssRules) for (const [, name] of rule.cssText.matchAll(/\/art\/([^"')]+)\.webp/g)) names.add(name!);
  return Promise.all([...names].map(loadPicture));
}

// The one in index.html, there from the first moment.
export function hideLoadingScreen() {
  const screen = document.getElementById('loading');
  screen?.classList.add('is-done');
  window.setTimeout(() => screen?.remove(), 300);
}

// `next` once all of its pictures are loaded, and until then what was there before it.
export function useWhenLoaded<T>(next: T, names: string[]): T {
  const [, redraw] = useReducer((n: number) => n + 1, 0);
  const shown = useRef(next);
  const missing = names.filter((name) => !pictures.get(name)?.loaded).join();
  useEffect(() => {
    if (!missing) return;
    let current = true;
    void Promise.all(missing.split(',').map(loadPicture)).then(() => {
      if (current) redraw();
    });
    return () => {
      current = false;
    };
  }, [missing]);
  if (!missing) shown.current = next;
  return shown.current;
}
