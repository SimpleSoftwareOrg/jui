// every text a component draws is told to a screen reader by that component, by one it lies in or by a part of its own: its name, value,
// description or one of its rows (#1438). Bullets of a masked field are not judged. The detail is the first four bytes of the text
export default (detail) => `drawn and not told: a text that begins "${Buffer.from([0, 8, 16, 24].map((at) => (detail >>> at) & 255).filter((byte) => byte)).toString()}"`;

// What is not told yet, by the type of the component that draws it, each line with the issue that says what a blind person misses there.
export const untold = {};
