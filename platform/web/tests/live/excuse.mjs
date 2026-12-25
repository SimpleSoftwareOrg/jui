// A page that says it is a finger's or a phone's plays by finger in every pass.
export const byFinger = (header, touch) => touch || header.pointer === 'touch' || header.device === 'phone';

// The reason why the web does not play the scenario this way, from its header's `notLive`: the names come from how the page is played, not from
// the pass alone (#1875). What cannot hold by touch cannot on WebGL2 by touch either. A `sometimes:PASS` names a difference that comes and
// goes: such a run is played and may pass or fail, and says which.
export function excuseOf(header, { webkit, webgl, touch }) {
  const finger = byFinger(header, touch);
  const names = webkit ? ['webkit'] : webgl ? ['webgl', ...(finger ? ['touch'] : [])] : [finger ? 'touch' : 'mouse'];
  for (const [passes, why] of Object.entries(header.notLive ?? {})) {
    const named = passes.split(',');
    const sometimes = names.some((name) => named.includes(`sometimes:${name}`));
    const name = passes === 'all' ? 'all' : names.find((each) => named.includes(each));
    if (sometimes || name) return { why: why.replace(' ', ': '), sometimes, name };
  }
  return undefined;
}

// An excused page has shown that it still fails: only its first failing check is told, so nothing after it is waited for.
export class StillFails extends Error {}

// Plays the steps of one page. An excused one ends at its first failing check; true when it did.
export async function playSteps(live, steps, after) {
  try {
    for (const step of steps) {
      await live.step(step);
      await after(step);
    }
    return false;
  } catch (error) {
    if (!(error instanceof StillFails)) throw error;
    return true;
  } finally {
    live.excused = false;
  }
}
