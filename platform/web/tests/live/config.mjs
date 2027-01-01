// What the live player is told on its command line and in the environment, and the numbers it works with.
import { join } from 'node:path';
import { loadTable } from '../../../../tools/scenario/js/records.mjs';
import { loadCatalogs } from '../../../../tools/scenario/js/catalogs.mjs';
import { webgl } from '../browser.mjs';
import { coreOf } from './core_file.mjs';

export { stepMicroseconds } from '../../../../tools/scenario/js/pace.mjs';

export const ownKeysEdit = 16;
export const [root, stage, profile, icd, runner, ...paths] = process.argv.slice(2);
export const ringCheck = process.env.RING_CHECK;
export const core = coreOf(process.env.LIVE_CORE || undefined);
export const dayMilliseconds = 86400000;
// A real tab would come in front of the page, which then draws no frames for every later scenario of this browser.
export const stubOpen = 'window.liveOpened = []; window.open = (url, target, features) => { window.liveOpened.push([url, target, features]); return null; };';
export const headerBytes = 224;
export const entryBytes = 8;
export const inputEntry = 1;
export const recordHeader = 16;
export const pointerUnit = 64;
export const tapSequence = 0x7fffffff;
export const offsite = /https?:\/\/(?!127\.0\.0\.1[:/])/;
export const sharedImageWarnings = /GL_INVALID_OPERATION: (invalid mailbox name\.|texture is not a shared image|glCopySubTextureCHROMIUM: The destination level of the destination texture must be defined\.)$/;
export const ring = { magic: 0x5249554a, headerBytes: 224, fontsAt: 152, fontSlots: 8, droppedAt: 220, frame: 3 };
// The page's clock, frames and timers are the test's (own_time.mjs), not the browser's.
export const ownClock = process.env.LIVE_CLOCK === 'test';
// So many ms of that time a file takes that the page asks for once it is there: a package, a picture, signs. 0: they come at once.
export const fileMs = ownClock ? Number(process.env.LIVE_LATE || 0) : 0;
export const settleWait = 2000;
export const digestWait = 5000;
export const nothingDrawn = 'cbf29ce484222325';
export const firstFrameWait = 30000;
// A page that draws nothing costs one wait per scenario, and a build that never draws stops after this many scenarios in a row.
export const nothingDrawnRuns = 3;
export class NothingDrawn extends Error {}
export const settleReads = 3;
export const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
export const cdpModifier = { alt: 1, control: 2, meta: 4, shift: 8 };
export const recordModifier = { shift: 1, control: 2, alt: 4, meta: 8 };
export const named = {
  Enter: 13, Backspace: 8, Tab: 9, Escape: 27, Space: 32, PageUp: 33, PageDown: 34, End: 35, Home: 36, ArrowLeft: 37, ArrowUp: 38,
  ArrowRight: 39, ArrowDown: 40, Insert: 45, Delete: 46, ContextMenu: 93,
};
export const cssCursor = ['default', 'pointer', 'text', 'col-resize'];
export const mirrorKeys = { increment: 'ArrowUp', decrement: 'ArrowDown', dismiss: 'Escape', scroll_forward: 'PageDown', scroll_backward: 'PageUp' };
export const textPhase = { commit: 1, delete_surrounding: 3, selection: 4, compose_region: 5 };
export const pointerPhase = { move: 3, cancel: 4, scroll: 5 };
export const touchButton = 256;
export const mousePointer = 1;
export const keyDown = 1;
export const webkit = Boolean(process.env.JUI_WEBKIT);
export const browserName = webkit ? 'WebKit' : 'Chrome';
export const touch = webkit || process.env.LIVE_TOUCH === '1';
export const scenarioLimit = Number(process.env.LIVE_LIMIT || 300) * 1000;
export const desktopScreen = [1280, 800];
export const slack = 1;
export const numberEdit = 8;
export const maskedEdit = 1;
