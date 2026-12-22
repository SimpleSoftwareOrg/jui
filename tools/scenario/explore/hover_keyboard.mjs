// The platform_keyboard column of catalogs/hover.tsv (#1016): a tap on each probe's first point, in an opening of its own, and the
// keyboard the core then asks for (the dump's `keyboard` line) must be the row's. A tap anywhere else in the region is a tap on a part
// with a row of its own.
export async function keyboardAfterTap(opening, [across, down]) {
  const at = (phase) => ({ pointer: [phase, across, down] });
  const [now] = await opening.play([at('down'), at('up'), { expect: {} }]);
  return now.keyboard;
}

export const keyboardFault = (row, asked) => (asked === row.platform_keyboard ? null
  : `wrong keyboard: a tap asks for ${asked}, expected ${row.platform_keyboard}: ${row.reason}`);
