// The fingers of a live scenario as Chrome's DevTools take them. A `pointer` line has no finger's number: a `down` while a finger is down is
// another finger, and a `move` or an `up` is that of the finger nearest to its point (#1875).
export class Fingers {
  held = [];

  nearest(x, y) {
    const far = (finger) => Math.hypot(finger.x - x, finger.y - y);
    return this.held.reduce((best, finger) => (best && far(best) <= far(finger) ? best : finger), undefined);
  }

  // What Chrome is sent for one line: a finger that lifts beside its last point moves there first.
  send(type, x, y) {
    if (type === 'touchCancel') {
      this.held = [];
      return [{ type, touchPoints: [] }];
    }
    if (type === 'touchStart') {
      const id = [1, 2, 3, 4, 5].find((free) => !this.held.some((finger) => finger.id === free));
      this.held.push({ x, y, id });
      return [this.all(type)];
    }
    const finger = this.nearest(x, y);
    if (!finger) return type === 'touchEnd' ? [{ type, touchPoints: [] }] : [{ type, touchPoints: [{ x, y, id: 1 }] }];
    const moves = type === 'touchMove' || finger.x !== x || finger.y !== y;
    Object.assign(finger, { x, y });
    const moved = moves ? [this.all('touchMove')] : [];
    return type === 'touchMove' ? moved : [...moved, this.lifted(finger)];
  }

  all(type) {
    return { type, touchPoints: this.held.map((finger) => ({ ...finger })) };
  }

  // Of several fingers Chrome wants the one that lifts, not those that stay; the last one lifts with an empty list.
  lifted(finger) {
    this.held = this.held.filter((other) => other !== finger);
    return { type: 'touchEnd', touchPoints: this.held.length ? [{ ...finger }] : [] };
  }
}
