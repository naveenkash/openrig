// A stand-in for the C++ backend so the UI runs in a plain browser
// (`npm run dev`). It mirrors src/app/commands/ closely enough to design and
// test the UI, one file per area; it makes no sound.
import type { Backend } from '../backend';
import { commands, on } from './host';
import { startMeters } from './meters';
import './app';
import './live';
import './looper';
import './midi';
import './modelCommands';
import './presets';
import './recorder';
import './recorderEdit';
import './rigCommands';
import './toneMatch';

export function createMockBackend(): Backend {
  startMeters();
  return {
    isNative: false,
    async invoke(command, args = {}) {
      const fn = commands[command];
      return fn ? fn(args) : { ok: false, error: `Unknown command: ${command}` };
    },
    on,
  };
}
