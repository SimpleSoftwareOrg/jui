import { createPage } from './gallery.mjs';

export const bound = (path) => ({ '@path': path });
export const catalogOf = (name) => `io.github.simplesoftwareorg.jui.${name}.v1`;

export function kit(name) {
  return (id, component, props = {}) => ({ id, '@catalogId': catalogOf(name), component, ...props });
}

export function toggle(action, { update }) {
  const { open, close } = action.context ?? {};
  return [...(open ? [update(open, true)] : []), ...(close ? [update(close, false)] : [])];
}

export function screen(name, build) {
  const surface = `gallery_${name}`;
  return {
    [surface]: (surfaceId = surface) => {
      const { sections, model, answer } = build();
      return createPage(surfaceId, sections, model, answer);
    },
  };
}
