// The look of the line on a page that does not start (main.js, startLine), loaded only then: in the page's colours, over the canvas, with a
// button and, small, what is wrong.
export function dress(line, reason = '') {
  line.style = 'position:absolute;z-index:99;box-sizing:border-box;max-width:100%;padding:1em;overflow-wrap:anywhere;font:1rem/1.4 system-ui,sans-serif;color:CanvasText;background:Canvas';
  const [button, small] = ['button', 'small'].map((tag) => document.createElement(tag));
  button.style = 'display:block;margin:1em 0;padding:.6em 1em;font:inherit';
  button.textContent = 'Reload';
  button.onclick = () => location.reload();
  // A file by its name, without the way to it and without the query, which may hold a secret.
  small.textContent = reason.split('\n')[0].replace(/^Error: |[^\s?]+\/|\?\S*/g, '');
  line.append(button, small);
}
