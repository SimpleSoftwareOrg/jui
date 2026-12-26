const smaller = [[320, 480], [240, 320]];
const defaults = { scheme: 'light', contrast: 'normal', motion: 'full', textScale: 100, scroll: 'android' };

function wellFormed(lines, touch) {
  let pressed = false;
  for (const line of lines) {
    const phase = line.pointer?.[0];
    if ((phase === 'down' && pressed) || (phase === 'up' && !pressed)) return false;
    if (touch && (line.hover || (phase === 'move' && !pressed))) return false;
    pressed = phase === 'down' ? true : phase === 'up' ? false : pressed;
  }
  return true;
}

function without(lines, at, count) {
  return [...lines.slice(0, at), ...lines.slice(at + count)];
}

function replaced(lines, at, line) {
  return lines.map((each, index) => (index === at ? line : each));
}

function dropChunks(state) {
  for (let size = Math.max(1, Math.floor(state.lines.length / 2)); size >= 1 && !state.stopped; size = size > 1 ? Math.floor(size / 2) : 0) {
    let at = 0;
    while (at < state.lines.length && !state.stopped) {
      if (!state.accept(without(state.lines, at, size))) at += size;
    }
  }
}

function dropPresses(state) {
  let at = 0;
  while (at < state.lines.length && !state.stopped) {
    const up = state.lines[at].pointer?.[0] === 'down' ? state.lines.findIndex((line, index) => index > at && line.pointer?.[0] === 'up') : -1;
    if (up < 0 || !state.accept(without(state.lines, at, up - at + 1))) at += 1;
  }
}

function shortenText(state) {
  for (let at = 0; at < state.lines.length && !state.stopped; at += 1) {
    let points = [...(state.lines[at].type ?? '')];
    while (points.length > 1 && !state.stopped) {
      const shorter = points.slice(0, Math.floor(points.length / 2));
      if (!state.accept(replaced(state.lines, at, { ...state.lines[at], type: shorter.join('') }))) break;
      points = shorter;
    }
  }
}

function dragsToTaps(state) {
  for (let at = 0; at < state.lines.length && !state.stopped; at += 1) {
    if (state.lines[at].pointer?.[0] !== 'down') continue;
    const up = state.lines.findIndex((line, index) => index > at && line.pointer && line.pointer[0] !== 'move');
    if (up < 0 || state.lines[up].pointer[0] !== 'up' || up === at + 1) continue;
    const [, across, down] = state.lines[at].pointer;
    const tap = [...state.lines.slice(0, at + 1), { ...state.lines[up], pointer: ['up', across, down] }, ...state.lines.slice(up + 1)];
    state.accept(tap);
  }
}

function reduceViewport(state) {
  for (let at = 0; at < state.head.length && !state.stopped; at += 1) {
    const viewport = state.head[at].viewport;
    if (!viewport) continue;
    for (const [width, height] of smaller.filter(([width, height]) => width * height < viewport[0] * viewport[1])) {
      if (state.stopped) break;
      if (state.acceptHead(replaced(state.head, at, { ...state.head[at], viewport: [width, height, ...viewport.slice(2)] }))) break;
    }
  }
}

function plainPreferences(state) {
  for (const [part, accept] of [['head', 'acceptHead'], ['lines', 'accept']]) {
    for (let at = 0; at < state[part].length && !state.stopped; at += 1) {
      const preferences = state[part][at].preferences;
      for (const key of Object.keys(preferences ?? {})) {
        if (state.stopped) break;
        if (state[part][at].preferences[key] === defaults[key]) continue;
        const rest = { ...state[part][at].preferences };
        delete rest[key];
        state[accept](replaced(state[part], at, { ...state[part][at], preferences: rest }));
      }
    }
  }
}

export function shrink(head, lines, reproduces, budget, touch = false, until = null) {
  const expired = () => until != null && Date.now() >= until;
  const state = {
    head,
    lines,
    runs: 0,
    stopped: false,
    tried(candidateHead, candidate) {
      if (this.runs >= budget) return false;
      if (expired()) {
        this.stopped = true;
        return false;
      }
      if (!wellFormed([...candidateHead, ...candidate], touch)) return false;
      this.runs += 1;
      const matched = reproduces(candidateHead, candidate);
      if (expired()) this.stopped = true;
      return matched;
    },
    accept(candidate) {
      if (candidate.length === 0 || !this.tried(this.head, candidate)) return false;
      this.lines = candidate;
      return true;
    },
    acceptHead(candidateHead) {
      if (!this.tried(candidateHead, this.lines)) return false;
      this.head = candidateHead;
      return true;
    },
  };
  let before = -1;
  while (state.lines.length !== before && state.runs < budget && !state.stopped) {
    if (expired()) {
      state.stopped = true;
      break;
    }
    before = state.lines.length;
    for (const pass of [dropChunks, dropPresses, shortenText, dragsToTaps, reduceViewport, plainPreferences]) {
      if (state.stopped) break;
      pass(state);
    }
  }
  return { lines: [...state.head, ...state.lines], runs: state.runs, stopped: state.stopped };
}
