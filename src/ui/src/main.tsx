import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import { App } from './App';
import { RigProvider } from './state/rig';
import './setup';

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
