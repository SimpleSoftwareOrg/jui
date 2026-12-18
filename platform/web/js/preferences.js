import { contrast, motion, scheme } from './records.js';

const queries = {
  dark: '(prefers-color-scheme: dark)',
  more: '(prefers-contrast: more)',
  forced: '(forced-colors: active)',
  reduce: '(prefers-reduced-motion: reduce)',
};

function createProbe() {
  const probe = document.createElement('div');
  probe.setAttribute('aria-hidden', 'true');
  Object.assign(probe.style, { position: 'fixed', left: '0', top: '0', width: '1px', height: '1rem', visibility: 'hidden', pointerEvents: 'none' });
  document.body.append(probe);
  return probe;
}

function readPreferences(lists, probe) {
  return {
    scheme: lists.dark.matches ? scheme.dark : scheme.light,
    contrast: lists.more.matches || lists.forced.matches ? contrast.high : contrast.normal,
    motion: lists.reduce.matches ? motion.reduced : motion.full,
    textScale: Math.round(probe.getBoundingClientRect().height * 6.25) || 100,
  };
}

export function watchPreferences(report) {
  const probe = createProbe();
  const lists = Object.fromEntries(Object.entries(queries).map(([name, query]) => [name, matchMedia(query)]));
  let last = '';
  const check = () => {
    const current = readPreferences(lists, probe);
    const key = JSON.stringify(current);
    if (key === last) return;
    last = key;
    report(current);
  };
  Object.values(lists).forEach((list) => list.addEventListener('change', check));
  const observer = new ResizeObserver(check);
  observer.observe(probe);
  check();
  return { destroy: () => { observer.disconnect(); Object.values(lists).forEach((list) => list.removeEventListener('change', check)); probe.remove(); } };
}
