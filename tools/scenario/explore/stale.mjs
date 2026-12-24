// A known line whose fault is cured. The cure and the removal of its line can come with two pull requests (#1418 closed the merge queue that way),
// so in a pull request and in the queue it is a warning. The night runs with JUI_STALE=red and is red for it (nightly.yml).

// Prints each line and returns how many of them make the sweep red.
export function tellStale(lines) {
  const red = process.env.JUI_STALE === 'red';
  for (const line of lines) console.log(red ? line : `${process.env.GITHUB_ACTIONS ? '::warning::' : 'warning: '}${line}`);
  return red ? lines.length : 0;
}
