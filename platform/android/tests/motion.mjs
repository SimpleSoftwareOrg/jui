#!/usr/bin/env node
// platform/android/tests/motion.mjs APK [PART]: what the Android app does with nobody touching it, and what an accessibility service can ask of it
// (#1100, #977). APK is //platform/android:jui_all_apk: every package is linked (the gallery app has no Toast) and JuiProbe is in it, which
// asks a node for an accessibility action as a service does. Needs adb with a device that has booted (emulator.sh) and node.
//   1. a Toast leaves on its own: nothing but the engine's own wake-up can take it down;
//   2. a list glides on after the finger has left, and ends: rows go by after the last touch, then no frame is shown any more;
//   3. the render thread sleeps between frames: the turns of its loop (the property debug.jui.count) stay near the frames it drew;
//   4. at rest, and hidden behind the home screen, with the agent there and without it, no thread of the app runs (#1166);
//   5. ACTION_FOCUS presses nothing, ACTION_CLICK presses once, ACTION_EXPAND and ACTION_COLLAPSE act only where the state differs.
//   6. ACTION_SCROLL_FORWARD and ACTION_SCROLL_BACKWARD bring every row of a table, a log and a list to whoever reads on, each once in order.
// PART (toast, glide, rest, actions, reading) runs that one alone. The device counts the frames itself (SurfaceFlinger), so 1 and 2 also judge an app that writes nothing. One line for each check. Exit 0:
// every check holds.
import { execFileSync, spawn } from 'node:child_process';
import { once } from 'node:events';
import { dirname, join } from 'node:path';
import { setImmediate as turn, setTimeout as sleep } from 'node:timers/promises';
import { fileURLToPath } from 'node:url';

const [apk, only] = process.argv.slice(2);
const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..');
const app = 'dev.jui.gallery';
const port = 8042;
const swipe = { from: 1400, to: 700, ms: 120 };
const focus = 1;
const click = 16;
const expand = 0x40000;
const collapse = 0x80000;
const forward = 0x1000;
const backward = 0x2000;
const lastRow = 99;
let failures = 0;
let agentLog = '';

function check(name, holds, detail) {
  console.log(`${holds ? 'ok  ' : 'FAIL'} android: ${name}${detail === undefined ? '' : ` (${detail})`}`);
  if (!holds) failures++;
}

// Every call of adb ends, with its answer or after two minutes with a line.
function adb(...words) {
  try {
    return execFileSync('adb', words, { encoding: 'utf8', maxBuffer: 1 << 26, stdio: ['ignore', 'pipe', 'ignore'], timeout: 120000 }).replaceAll('\r', '');
  } catch (error) {
    if (error.code === 'ETIMEDOUT') check(`no answer in 120 s from adb ${words.join(' ')}`, false);
    throw error;
  }
}
const shell = (line) => adb('shell', line);
const upMs = () => Number(shell('cat /proc/uptime').split(' ')[0]) * 1000;

// The device asks itself for the tree until it shows TEXT, and not BUT, for so many seconds in all; a dump that fails is no answer. A last
// question comes when they are over.
function until(text, seconds, but) {
  const has = (each) => `grep -qE " text=\\"[^\\"]*${each}[^>]* package=\\"dev.jui.gallery\\"" ${dumped}`;
  try {
    shell(`timeout ${seconds} sh -c 'until ${dump}; ${has(text)}${but ? ` && ! ${has(but)}` : ''}; do :; done'`);
    return true;
  } catch {
    return shows(text) && !(but && shows(but));
  }
}

const dumped = '/sdcard/jui-tree.xml';
const dump = `rm -f ${dumped}; uiautomator dump ${dumped} > /dev/null 2>&1`;

// The nodes of the app as an accessibility service sees them: [text, top], or none while the dump fails.
function tree() {
  try {
    return [...shell(`${dump}; cat ${dumped}`).matchAll(/ text="([^"]*)"[^>]* package="dev\.jui\.gallery"[^>]* bounds="\[-?\d+,(-?\d+)\]/g)]
      .map(([, text, top]) => [text, Number(top)]);
  } catch {
    return [];
  }
}
const shows = (text) => tree().some(([found]) => found.includes(text));

// When the window's last frames (at most 127) came on screen, in ms of the device's clock.
function frames() {
  const layer = shell('dumpsys SurfaceFlinger --list').split('\n').filter((line) => line.startsWith(`${app}/`)).at(-1);
  return shell(`dumpsys SurfaceFlinger --latency '${layer}'`).split('\n').slice(1).map((line) => Number(line.split('\t')[1]) / 1e6)
    .filter((time) => time > 0 && time < 1e12);
}

// The last thing the render thread wrote before it went to sleep: the turns of its loop and the frames it drew, since the start.
function asleep() {
  const line = adb('logcat', '-d', '-s', 'jui').split('\n').filter((each) => each.includes('asleep after turns and frames')).at(-1);
  const [turns, drawn] = line?.split(' ').slice(-2).map(Number) ?? [];
  return line && { turns, drawn };
}

async function open(screen, text) {
  shell(`am force-stop ${app}`);
  shell(`setprop debug.jui.screen ${screen}`);
  adb('logcat', '-c');
  shell(`am start -W -n ${app}/android.app.NativeActivity`);
  return until(text, 60);
}

function ask(...asked) {
  const path = shell(`pm path ${app}`).split('\n')[0].replace('package:', '');
  const said = shell(`CLASSPATH=${path}:/system/framework/uiautomator.jar app_process /system/bin dev.jui.platform.JuiProbe ${asked.join(' ')}`);
  return said.trim().split('\n').map((line) => line.split(' ').at(-1)).join(' ');
}

async function toast() {
  check('the Toast shows', await open('toast', 'Order 42 sent'));
  await sleep(20000);
  check('the Toast of 15 s has left with nobody touching the screen', !shows('Order 42 sent') && shows('Orders'));
}

const firstRow = () => Math.min(...tree().map(([text]) => /^Row (\d+)$/.exec(text)).filter(Boolean).map(([, number]) => Number(number)));

// One swipe and what came after it: how far the list went, its frames of the first 6 s and of the 5 s after those.
async function fling() {
  const from = firstRow();
  const before = asleep();
  shell(`input swipe 540 ${swipe.from} 540 ${swipe.to} ${swipe.ms}`);
  const released = upMs();
  await sleep(6000);
  const shown = frames();
  const after = asleep();
  await sleep(5000);
  const later = frames().filter((time) => time > shown.at(-1));
  return { rows: firstRow() - from, ended: Math.round(shown.at(-1) - released), later: later.length, before, after };
}

// On a device that gets no processor the last touches of a swipe come late, the finger seems to rest before it leaves, and rightly nothing
// glides. So a swipe without a glide is told and swiped again, twice at most; an app that never glides fails all three.
async function glide() {
  check('the list shows', await open('rows', 'Row 3'));
  const height = (tree().find(([text]) => text === 'Row 3')?.[1] ?? 0) - (tree().find(([text]) => text === 'Row 2')?.[1] ?? 0);
  const dragged = Math.ceil((swipe.from - swipe.to) / height);
  await sleep(3000);
  let flung = await fling();
  for (let again = 0; again < 2 && flung.rows <= dragged + 2; again++) {
    console.log(`note android: a swipe went ${flung.rows} rows, the finger alone gives ${dragged}; swiped once more`);
    flung = await fling();
  }
  check('the list glides on after the finger', flung.rows > dragged + 2, `${flung.rows} rows, the finger alone gives ${dragged}`);
  check('the glide ends and at rest no frame comes', flung.later === 0 && flung.ended < 5000,
    `the last frame ${flung.ended} ms after the release, ${flung.later} in 5 s of rest`);
  const { before, after } = flung;
  const [turns, drawn] = before && after ? [after.turns - before.turns, after.drawn - before.drawn] : [];
  check('the render thread sleeps between the frames of a glide', turns <= 2 * drawn + 20, `${turns} turns for ${drawn} frames`);
}

// How often each thread of the app was given the processor since it started: [tid, name, times]. The device counts. The two threads of JUI
// (jui-render, jui-agent) must not run at all. The Java runtime tidies up and the system calls the app (binder), a few times and not for
// long; what runs more than 5 times a second is a loop, whoever has it.
const systemTimes = 25;
function threads() {
  const pid = shell(`pidof ${app}`).trim();
  const lines = shell(`cat /proc/${pid}/task/*/status`).split('\n');
  const values = (name) => lines.filter((line) => line.startsWith(`${name}:`)).map((line) => line.split('\t')[1]);
  const [names, ids, slept, pushed] = ['Name', 'Pid', 'voluntary_ctxt_switches', 'nonvoluntary_ctxt_switches'].map(values);
  return ids.map((id, at) => [id, names[at], Number(slept[at]) + Number(pushed[at])]);
}

async function ran() {
  const before = new Map(threads().map(([id, , times]) => [id, times]));
  await sleep(5000);
  return threads().map(([id, name, times]) => ({ name, times: times - (before.get(id) ?? 0) })).filter(({ times }) => times > 0);
}

function still(name, awake) {
  check(name, awake.every(({ name: thread, times }) => times <= (thread.startsWith('jui-') ? 0 : systemTimes)), `runs in 5 s: ${awake.map(({ name: thread, times }) => `${thread} ${times}`).join(', ') || 'none'}`);
}

async function rest() {
  check('the list shows again', await open('rows', 'Row 3'));
  await sleep(8000);
  still('at rest no thread of the app runs', await ran());
  shell('input keyevent KEYCODE_HOME');
  await sleep(5000);
  still('hidden, no thread of the app runs', await ran());
  shell('setprop debug.jui.server 10.0.2.2:9');
  shell(`am force-stop ${app}`);
  shell(`am start -W -n ${app}/android.app.NativeActivity`);
  await sleep(15000);
  shell('input keyevent KEYCODE_HOME');
  await sleep(5000);
  still('hidden with no agent to be reached, no thread of the app runs', await ran());
  shell(`setprop debug.jui.server 10.0.2.2:${port}`);
}

// The screen has rested for a second, and what the agent wrote until then is read.
async function rested() {
  tree();
  await turn();
}

const presses = () => agentLog.split('"sourceComponentId":"button_primary"').length - 1;

// The agent tells of more presses than NUMBER, or does so within 5 s.
async function pressed(number) {
  const signal = AbortSignal.timeout(5000);
  try {
    while (presses() <= number) await once(agent.stdout, 'data', { signal });
  } catch { /* too late: the check says so */ }
}

async function actions() {
  check('the gallery shows', await open('gallery', 'Primary'));
  const focused = ask('Primary', focus);
  await rested();
  check('ACTION_FOCUS on a Button is taken and presses nothing', focused === 'done' && presses() === 0, `${focused}, ${presses()} presses`);
  const before = presses();
  const clicked = ask('Primary', click);
  await pressed(before);
  await rested();
  check('ACTION_CLICK presses it once', clicked === 'done' && presses() === before + 1, `${clicked}, ${presses() - before} presses`);
  check('the form shows', await open('scenario_form_select', 'Drink'));
  const closed = ask("'Drink, Choose'", collapse);
  check('ACTION_COLLAPSE on a closed Select is refused and opens nothing', closed === 'refused' && !shows('Flat white'), closed);
  const opened = ask("'Drink, Choose'", expand);
  check('ACTION_EXPAND opens it', opened === 'done' && until('Flat white', 5), opened);
  const again = ask("'Drink, Choose'", expand);
  check('ACTION_EXPAND on the open one is refused and closes nothing', again === 'refused' && shows('Flat white'), again);
  check('the picker dialog shows', await open('picker', 'Trip'));
  const expanded = ask("'Stay, 2026-12-24 - 2026-12-27'", expand);
  check('ACTION_EXPAND opens the DateRangePicker', expanded === 'done' && until('Stay, 2026-12-24', 5, 'Stay, 2026-12-24 - 2026-12-27'), expanded);
  const collapsed = ask("'Stay, 2026-12-24'", collapse);
  check('ACTION_COLLAPSE closes the open DateRangePicker and keeps its Dialog open', collapsed === 'done' && until('Stay, 2026-12-24 - 2026-12-27', 5) && shows('Trip'), collapsed);
  check('the collapse dialog shows', await open('collapse', 'Choices'));
  const treeCollapse = ask('Folder', collapse);
  check('ACTION_COLLAPSE on an expanded TreeItem leaves its Dialog open', treeCollapse === 'done' && shows('Choices'), treeCollapse);
  const fixedCollapse = ask("'Fixed, 2026-12-10'", collapse);
  check('ACTION_COLLAPSE on a read-only open DateRangePicker is refused and leaves its Dialog open', fixedCollapse === 'refused' && shows('Choices'), fixedCollapse);
}

const told = (pattern) => tree().map(([text]) => pattern.exec(text)).filter(Boolean).map(([, number]) => Number(number)).sort((one, two) => one - two);

// A screen reader that reads on (#1677): it asks the container to scroll at the last row told and goes on from there. So each page must still
// tell the row it stands on, the rows of a page follow each other, and the service gets the event that it waits for.
async function readOn(screen, word, start) {
  const [pattern, name] = [new RegExp(`^${word} (\\d+)$`), (row) => `${word} ${row}`];
  check(`${screen} shows`, await open(screen, name(start)));
  let page = told(pattern);
  const heard = new Set(page);
  const faults = [];
  // Reads on until the page refuses, always from the last row told, and says what the refusal met.
  const walk = (action, edge) => {
    for (let steps = 0; steps < 40 && faults.length < 3; steps++) {
      const stands = edge(page);
      const answer = ask(`'${name(stands)}'`, action);
      if (answer === 'refused') return stands;
      page = told(pattern);
      page.forEach((row) => heard.add(row));
      if (answer !== 'done' || !page.includes(stands) || page.at(-1) - page[0] !== page.length - 1) faults.push(`at ${stands}: ${answer}, then ${page[0]} to ${page.at(-1)}, ${page.length} rows`);
    }
    return undefined;
  };
  const ways = [[forward, (rows) => rows.at(-1), lastRow], [backward, (rows) => rows[0], 0]];
  const [there, back] = start === 0 ? ways : ways.reverse();
  const end = walk(...there);
  check(`${screen}: read from one end to the other, none left out, and refused only there`, heard.size === lastRow + 1 && !faults.length && end === there[2], `${heard.size} of ${lastRow + 1} rows, refused at ${end}; ${faults.join('; ')}`);
  heard.clear();
  page.forEach((row) => heard.add(row));
  const home = walk(...back);
  check(`${screen}: and back again`, heard.size === lastRow + 1 && !faults.length && home === back[2], `${heard.size} of ${lastRow + 1} rows, refused at ${home}; ${faults.join('; ')}`);
}

async function reading() {
  await readOn('scenario_table_read_on', 'Name', 0);
  await readOn('scenario_log_read_on', 'line', lastRow);
  await readOn('scenario_list_read_on', 'Item', 0);
}

const agent = spawn(process.execPath, [join(root, 'platform/android/serve.mjs'), '--port', String(port)], { stdio: ['ignore', 'pipe', 'inherit'] });
agent.stdout.on('data', (bytes) => { agentLog += bytes; });
try {
  adb('wait-for-device');
  try { adb('uninstall', app); } catch { /* not installed */ }
  adb('install', '-r', apk);
  shell('settings put global hide_error_dialogs 1');
  shell('input keyevent KEYCODE_WAKEUP');
  shell('wm dismiss-keyguard');
  shell(`setprop debug.jui.server 10.0.2.2:${port}`);
  shell('setprop debug.jui.count 1');
  for (const part of [toast, glide, rest, actions, reading]) if (!only || part.name === only) await part();
} finally {
  agent.kill();
  shell("setprop debug.jui.count ''");
  shell("setprop debug.jui.server ''");
}
process.exit(failures ? 1 : 0);
