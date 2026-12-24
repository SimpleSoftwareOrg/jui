// Which of the two cores a live pass plays (docs/web-driver.md, "Replay ring upload"), and whether the page really had it.
export const coreFiles = { plain: 'jui.wasm', recording: 'jui.recording.wasm' };

// run.sh names the core of each pass in LIVE_CORE; a run by hand and WebKit play what most pages load.
export function coreOf(named = 'plain') {
  if (!(named in coreFiles)) throw new Error(`LIVE_CORE=${named} is none of: ${Object.keys(coreFiles).join(' ')}`);
  return named;
}

// The answer of the page's uploadReplay() says which core it has: the plain one has no ring to give. A page of the plain pass names no
// `replay`, so the recording core in its place answers that there is no URL.
export function coreFault(core, answer) {
  const has = answer.reason === 'off' ? 'plain' : 'recording';
  return has === core ? '' : `core file: this pass plays ${coreFiles[core]}, but the page's core ${has === 'plain' ? 'records nothing' : 'has a replay ring'}: ${JSON.stringify(answer)}`;
}
