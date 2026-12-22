// every target (`frame.targets[]`: the hit area, not the visual box) that is wholly on screen (not hidden, inside the viewport and every
// enclosing scroll container, above an open modal's floor) is at least 24 CSS px on its short side, or its 24 px circle (radius 12 around
// its centre) meets no other target and no other small target's circle (WCAG 2.2 SC 2.5.8, spacing exception; a target inside another does
// not count). In a phone run (`"device": "phone"`) the bound is 44 CSS px, with no exception. Targets partly scrolled out are skipped
export default (detail) => `hit area ${detail} CSS px on its short side`;
