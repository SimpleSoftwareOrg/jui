const repository = 'https://github.com/SimpleSoftwareOrg/jui';
const bundle = 'findings/';
const list = document.getElementById('findings');
const about = document.getElementById('about');

function make(tag, text, attributes = {}) {
  const node = document.createElement(tag);
  if (text != null) node.textContent = text;
  for (const [name, value] of Object.entries(attributes)) node.setAttribute(name, value);
  return node;
}

function issueLink(label, title, labels, lines) {
  const query = new URLSearchParams({ title, labels: labels.join(','), body: lines.join('\n') });
  return make('a', label, { href: `${repository}/issues/new?${query}`, target: '_blank', rel: 'noopener' });
}

function charterText(charter) {
  if (!charter) return 'by hand';
  if (charter.class) return [`LLM charter ${charter.charter ?? 'none'}`, `start ${charter.start}`, charter.pointer, `viewport ${charter.viewport}`].join(', ');
  const parts = [`seed ${charter.seed}`, `generator ${charter.generator}`, `start ${charter.start}`, charter.pointer];
  if (charter.viewport) parts.push(`viewport ${charter.viewport}`);
  if (charter.textScale && charter.textScale !== 100) parts.push(`text ${charter.textScale} %`);
  return parts.join(', ');
}

function frame(caption, image) {
  const figure = make('figure');
  if (image) figure.append(make('img', null, { src: bundle + image, alt: caption, loading: 'lazy' }));
  figure.append(make('figcaption', image ? caption : `${caption}: no image`));
  return figure;
}

function playQuery(finding) {
  const [theme, mode, density] = finding.matrix.split('-');
  return new URLSearchParams({ view: `scenario:found/${finding.name}`, theme, mode, density }).toString();
}

function card(finding, build) {
  const article = make('article');
  const subject = [finding.type, finding.component].filter(Boolean).join(' ');
  const fixed = finding.status === 'fixed';
  article.append(make('h2', fixed ? `${finding.rule}: fixed, kept as a regression scenario` : `${finding.rule} on ${subject || 'the screen'}`));
  const facts = make('dl');
  const fact = (name, value) => facts.append(make('dt', name), make('dd', value));
  fact('Class', finding.rule);
  if (!fixed) fact('Signature', finding.signature);
  fact('Matrix', fixed ? `${finding.matrix}: the scenario no longer shows the finding` : `${finding.matrix}, frame ${finding.frame}`);
  fact('Charter', charterText(finding.charter));
  fact('Last input', finding.lastInput ? JSON.stringify(finding.lastInput) : 'none');
  if (!fixed) fact('Proposed check', finding.proposedCheck ?? `keep ${finding.scenario} in scenarios/found/ as a regression scenario under the ${finding.rule} invariant`);
  fact('Rationale', finding.rationale.replace(/`/g, '') || finding.title);
  const issues = make('dd');
  for (const number of finding.issues) issues.append(make('a', `#${number} `, { href: `${repository}/issues/${number}` }));
  if (!finding.issues.length) issues.textContent = 'none yet';
  facts.append(make('dt', 'Issues'), issues);
  article.append(facts);
  const frames = make('div', null, { class: 'frames' });
  frames.append(frame('before the last input', finding.before), frame(fixed ? 'now, after the last input' : `at the finding (frame ${finding.frame})`, finding.at));
  article.append(frames);
  const actions = make('div', null, { class: 'actions' });
  const summary = [`Class: ${finding.rule}`, `Signature: ${finding.signature}`, `Scenario: scenarios/found/${finding.scenario}`, `Build: ${build}`, '', 'Epic: #265'];
  actions.append(make('a', 'Play', { href: `index.html?${playQuery(finding)}` }), make('a', 'Scenario', { href: bundle + finding.scenario }));
  if (fixed) {
    article.append(actions);
    return article;
  }
  actions.append(
    issueLink('Accept', `Explorer: ${finding.rule} on ${subject || 'the screen'}`, ['ux-checks', finding.lane], summary),
    issueLink('Reject', `Explorer: not a bug: ${finding.signature}`, ['ux-checks'], ['Reason (for the agent\'s not-a-bug list): ', '', ...summary]),
    issueLink('Duplicate', `Explorer: duplicate: ${finding.signature}`, ['ux-checks', 'duplicate'], ['Duplicate of #', '', ...summary]),
  );
  article.append(actions);
  return article;
}

async function show() {
  const reply = await fetch(`${bundle}findings.json`).catch(() => null);
  if (!reply?.ok) {
    about.textContent = 'No findings bundle here.';
    return;
  }
  const { build, findings } = await reply.json();
  const open = findings.filter((finding) => finding.status !== 'fixed').length;
  about.textContent = `${findings.length} findings of the seeded explorer (${open} open, ${findings.length - open} fixed), bundled from build ${build.slice(0, 7)}. Nothing is stored or sent from this page; the buttons open a prefilled GitHub issue.`;
  about.append(' ', make('a', 'Build', { href: `${repository}/commit/${build}` }));
  for (const finding of findings) list.append(card(finding, build));
}

show();
