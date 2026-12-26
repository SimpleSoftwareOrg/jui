// The fingers of a live scenario as Chrome's DevTools take them.
import { freeNumber, nearest } from '../../../../tools/scenario/js/fingers.mjs';

export class Fingers {
  held = [];

  nearest(x, y) {
    return nearest(this.held, x, y);
  }

  // What Chrome is sent for one line: a finger that lifts beside its last point moves there first.
  send(type, x, y) {
    if (type === 'touchCancel') {
      this.held = [];
      return [{ type, touchPoints: [] }];
    }
    if (type === 'touchStart') {
      this.held.push({ x, y, id: freeNumber(this.held, 1) });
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
