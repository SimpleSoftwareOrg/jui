// when an overlay's focus scope closes with focus inside it, and no pointer press moved focus elsewhere, focus is on the scope's opener in
// the same frame (if the opener is still a target). A Tab or Shift+Tab that closes it may instead move focus on to another target, the next
// stop (catalog #364, core #363); losing focus still fails. A page that was deleted (`deleteSurface`) has no opener any more: its scopes are
// forgotten, and a page built anew under the same ids starts without them
export default () => 'an overlay closed with focus inside it, and focus did not return to its opener';
