import { createGallery } from './gallery.mjs';
import { createRows } from './rows.mjs';
import { createTill } from './till.mjs';

export const screens = { gallery: createGallery, rows: createRows, till: createTill };

export function createAgent(screen) {
  const create = screens[screen];
  if (!create) throw new Error(`unknown screen ${screen}; known: ${Object.keys(screens).join(', ')}`);
  return create();
}

export function respond(agent, message) {
  const action = message.action ?? message;
  return agent.act(action);
}
