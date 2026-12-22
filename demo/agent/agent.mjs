import { createGallery, createMore } from './gallery.mjs';
import { createIssues } from './issues.mjs';
import { inputScreens } from './packages_input.mjs';
import { viewScreens } from './packages_view.mjs';
import { createRows } from './rows.mjs';
import { createTill } from './till.mjs';

export const screens = { gallery: createGallery, gallery_more: createMore, issue_picker: createIssues, rows: createRows, till: createTill, ...viewScreens, ...inputScreens };

export function createAgent(screen) {
  const create = screens[screen];
  if (!create) throw new Error(`unknown screen ${screen}; known: ${Object.keys(screens).join(', ')}`);
  return create();
}

export function respond(agent, message) {
  const action = message.action ?? message;
  return agent.act(action);
}
