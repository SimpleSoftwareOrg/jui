// What a screen reader says of each thing on the page that can be pressed or focused: the name Chrome computes for its element in the
// accessibility mirror (`computedName`, from the same tree a reader gets). The core's rule `accessible_name` judges the core's nodes; this
// one judges what the browser makes of the elements, where a role in between can swallow the words. A name must be there and, when it is no
// label of its own, hold every word inside in reading order: "21:30" alone is no name for a row that also says "Sat 16".

function wrongNames() {
  // What only holds others together has the focus for a moment when a dialog, a menu or a drawer opens, and a reader says what it stands in. Where such a
  // thing is a stop of its own, the core's rule asks for its name.
  const pressed = '[tabindex]:not(:not([role]), [role=list], [role=menu], [role=navigation]), [role=button], [role=link], [role=tab], [role=menuitem], [role=checkbox], [role=radio], '
    + '[role=switch], [role=option], [role=treeitem]';
  const hidden = (element) => element.closest('[aria-hidden=true]') !== null;
  const wordsOf = (element) => {
    if (hidden(element)) return [];
    const own = element.getAttribute('aria-valuetext') || element.getAttribute('aria-label');
    if (own) return [own];
    return [...element.childNodes].flatMap((child) => (child.nodeType === 3 ? [child.data] : wordsOf(child)));
  };
  const plain = (text) => text.replace(/\s+/g, ' ').trim();
  const wrong = [];
  for (const element of document.querySelectorAll('[data-jui-a11y] *')) {
    if (!element.matches(pressed) || hidden(element)) continue;
    const name = plain(element.computedName);
    let at = 0;
    const lost = element.hasAttribute('aria-label') ? [] : wordsOf(element).map(plain).filter((word) => {
      const found = name.indexOf(word, at);
      if (found >= 0) at = found + word.length;
      return found < 0;
    });
    if (!name || lost.length) wrong.push({ id: element.id, role: element.getAttribute('role'), name, lost });
  }
  return wrong;
}

export const wrongNamesQuery = `(${wrongNames})()`;
