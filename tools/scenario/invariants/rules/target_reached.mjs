// a tap at the centre of every target that is wholly on screen (as for target_size) reaches that target or a control inside it, unless an
// open anchored panel lies there, or a toast lies there over the page or an older toast. A toast over an open menu took the tap meant for
// Void (#889); one over a Sheet its button (#729)
export default (detail) => `a tap at its centre ${detail === 0 ? 'reaches nothing' : `reaches another component (slot ${detail})`}`;
