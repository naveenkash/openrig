import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import { App } from './App';
import { installTextures } from './gear/textures';
import { RigProvider } from './state/rig';
import '@fontsource/inter/latin-400.css';
import '@fontsource/inter/latin-600.css';
import '@fontsource/inter/latin-700.css';
import '@fontsource/barlow-condensed/latin-600.css';
import '@fontsource/barlow-condensed/latin-700.css';
import '@fontsource/barlow-condensed/latin-800.css';
import '@fontsource/yellowtail/latin-400.css';
import './styles.css';
import './tailwind.css';

installTextures();

// Plugin windows shouldn't behave like web pages: no text selection on
// drag, no browser context menu (we show our own).
document.addEventListener('contextmenu', (e) => {
  if (!(e.target instanceof HTMLInputElement)) e.preventDefault();
});

createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <RigProvider>
      <App />
    </RigProvider>
  </StrictMode>,
);
