const SAMPLES = {
  c: '#include <stdio.h>\n\nint main(void) {\n    int i = 1;\n    int sum = 0;\n    while (i <= 5) {\n        sum = sum + i;\n        i = i + 1;\n    }\n    printf("%d\\n", sum);\n    return 0;\n}\n',
  cpp: '#include <iostream>\nusing namespace std;\n\nint main() {\n    int i = 1;\n    int sum = 0;\n    while (i <= 5) {\n        sum = sum + i;\n        i = i + 1;\n    }\n    cout << sum << endl;\n    return 0;\n}\n',
  java: 'public class Main {\n    public static void main(String[] args) {\n        int i = 1;\n        int sum = 0;\n        while (i <= 5) {\n            sum = sum + i;\n            i = i + 1;\n        }\n        System.out.println(sum);\n    }\n}\n',
};

const $ = (id) => document.getElementById(id);
const languageBox = $('language'), codeBox = $('code'), gutter = $('gutter');
const resultBox = $('result'), tabsBox = $('tabs'), statusBox = $('status'), runButton = $('run'), stdinBox = $('stdin');

const saved = {};   
let current = languageBox.value;
let tabs = [];      

function show(text, bad) {
  resultBox.textContent = text;
  resultBox.className = bad ? 'bad' : '';
}

function setTabs(list, defaultName) {
  tabs = list;
  tabsBox.textContent = '';
  list.forEach((t) => {
    const b = document.createElement('button');
    b.textContent = t.name;
    b.onclick = () => selectTab(t.name);
    tabsBox.appendChild(b);
  });
  selectTab(defaultName);
}

function selectTab(name) {
  const tab = tabs.find((t) => t.name === name) || tabs[0];
  if (!tab) return;
  [...tabsBox.children].forEach((b) => b.classList.toggle('active', b.textContent === tab.name));
  show(tab.text || '(empty)', tab.bad);
}

function updateGutter() {
  const n = codeBox.value.split('\n').length;
  let text = '';
  for (let i = 1; i <= n; i++) text += i + '\n';
  gutter.textContent = text;
  gutter.scrollTop = codeBox.scrollTop;
}

const PHASE_ORDER = ['Lexical', 'Syntax', 'Semantic', 'ICG', 'Optimization', 'CodeGen'];
function resetPhases() {
  document.querySelectorAll('.phase').forEach((p) => p.classList.remove('ok', 'fail'));
}
function showPhases(r) {
  resetPhases();
  const failed = r.errors && r.errors.length ? r.errors[0].kind : null; 
  let stop = false;
  PHASE_ORDER.forEach((name) => {
    if (stop) return;
    const el = document.querySelector(`.phase[data-phase="${name}"]`);
    if (name === failed) { el.classList.add('fail'); stop = true; }
    else if (r.ok || PHASE_ORDER.indexOf(name) < PHASE_ORDER.indexOf(failed)) el.classList.add('ok');
  });
}

function showResult(r) {
  const p = r.phases || {};
  const errors = r.errors.map((e) => `${e.kind} error at line ${e.line}: ${e.message}`).join('\n') || 'No errors.';
  let output = r.output || '';
  if (r.runError) output += `\n[Runtime error: ${r.runError}]`;
  const list = [];
  if (r.ok) list.push({ name: 'Output', text: output || '(the program printed nothing)', bad: !!r.runError });
  list.push(
    { name: 'Tokens', text: p.tokens },
    { name: 'AST', text: p.ast },
    { name: 'Symbol table', text: p.symbols },
    { name: 'TAC', text: p.tac },
    { name: 'Optimized', text: p.optimized },
    { name: 'Target code', text: p.target },
    { name: 'Errors', text: errors, bad: !r.ok },
  );
  setTabs(list, r.ok ? 'Output' : 'Errors');
  showPhases(r);
  statusBox.textContent = r.ok ? 'Compilation successful.' : `Compilation failed: ${r.errors.length} error(s).`;
  statusBox.className = r.ok ? 'good' : 'bad';
}

async function run() {
  runButton.disabled = true;
  statusBox.textContent = 'Compiling...';
  statusBox.className = '';
  try {
    const res = await fetch('/api/compile', {
      method: 'POST',
      body: JSON.stringify({ language: current, code: codeBox.value, stdin: stdinBox.value }),
    });
    const r = await res.json();
    if (!res.ok || r.setup || !r.errors) {
      setTabs([], ''); show(r.message || 'Request failed.', true);
      statusBox.textContent = '';
      resetPhases();
    } else {
      showResult(r);
    }
  } catch (e) {
    setTabs([], ''); show('Could not reach the server: ' + e.message, true);
    statusBox.textContent = '';
  }
  runButton.disabled = false;
}

function switchLanguage() {
  saved[current] = codeBox.value;
  current = languageBox.value;
  codeBox.value = saved[current] ?? SAMPLES[current];
  updateGutter();
  setTabs([], '');
  show('Press Compile & Run to see the result.');
  statusBox.textContent = '';
  resetPhases();
}

async function checkHealth() {
  try {
    const h = await (await fetch('/api/health')).json();
    [...languageBox.options].forEach((o) => {
      if (!h[o.value]) { o.textContent += ' (compiler not built)'; }
    });
  } catch (e) { }
}

languageBox.onchange = switchLanguage;
runButton.onclick = run;
document.addEventListener('keydown', (e) => { if (e.ctrlKey && e.key === 'Enter') run(); });
codeBox.addEventListener('input', updateGutter);
codeBox.addEventListener('scroll', () => { gutter.scrollTop = codeBox.scrollTop; });
codeBox.addEventListener('keydown', (e) => {
  if (e.key !== 'Tab') return;
  e.preventDefault();
  codeBox.setRangeText('    ', codeBox.selectionStart, codeBox.selectionEnd, 'end');
});

codeBox.value = SAMPLES[current];
updateGutter();
checkHealth();
