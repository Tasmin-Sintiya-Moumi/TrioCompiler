// run-tests.js - the automated test runner

const assert = require('assert');
const fs = require('fs');
const path = require('path');
const service = require('../services/compilerService');
const { runTac } = require('../utils/tacInterpreter');
const { server } = require('../server');

const COMPILER_DIR = path.join(__dirname, '..', '..', 'compiler');
const built = service.availability();

// what each valid program must print (valid_print also prints a bool in C++ and Java)
const EXPECTED_OUTPUT = {
  variables: '15\n2.5\n',
  multiple_declarations: { c: 'Sum = 10\n', cpp: 'Sum = 10\n' },
  expressions: '14\n5\n4\n3.0\n14\n',
  if_else: '7\n1\n',
  while: '15\n',
  print: { c: '4\n9\n3.14\n2\n', cpp: '4\n9\n3.14\n2\n1\n', java: '4\n9\n3.14\n2\ntrue\n' },
};

// what each invalid program must report first
const EXPECTED_ERROR = {
  token: 'Lexical',
  syntax: 'Syntax',
  semicolon: 'Syntax',
  undeclared: 'Semantic',
  mismatch: 'Semantic',
};

// "valid_if_else.c" / "ValidIfElse.java" -> "if_else"; "InvalidToken.java" -> "token"
function topic(file) {
  let name = path.basename(file, path.extname(file));
  if (/^[A-Z]/.test(name)) name = name.replace(/([a-z])([A-Z])/g, '$1_$2').toLowerCase();
  name = name.replace(/^(valid_|invalid_)/, '');
  return name
    .replace('undeclared_variable', 'undeclared')
    .replace('type_mismatch', 'mismatch')
    .replace('missing_semicolon', 'semicolon');
}

const cases = [];
const test = (name, fn, language) => cases.push({ name, fn, language });

for (const language of service.LANGUAGES) {
  const base = path.join(COMPILER_DIR, language, 'tests');

  for (const file of fs.readdirSync(path.join(base, 'valid')).sort()) {
    test(`${language.padEnd(4)} valid   ${file}`, async () => {
      const code = fs.readFileSync(path.join(base, 'valid', file), 'utf8');
      const r = await service.compile(language, code);
      assert.ok(!r.setup, r.message);
      assert.strictEqual(r.ok, true, JSON.stringify(r.errors));
      for (const key of ['tokens', 'ast', 'symbols', 'tac', 'optimized', 'target'])
        assert.ok(r.phases[key], `missing phase output: ${key}`);

      const want = EXPECTED_OUTPUT[topic(file)];
      const expected = typeof want === 'string' ? want : want[language];
      assert.strictEqual(r.runError, null);
      assert.strictEqual(r.output, expected, 'output of the optimized code');
      assert.strictEqual(runTac(r.phases.tac, r.phases.symbols, language).output, expected, 'output of the plain TAC');
      assert.ok(r.phases.optimized.split('\n').length <= r.phases.tac.split('\n').length, 'optimizer made the code longer');
    }, language);
  }

  for (const file of fs.readdirSync(path.join(base, 'invalid')).sort()) {
    test(`${language.padEnd(4)} invalid ${file}`, async () => {
      const code = fs.readFileSync(path.join(base, 'invalid', file), 'utf8');
      const r = await service.compile(language, code);
      assert.ok(!r.setup, r.message);
      assert.strictEqual(r.ok, false, 'the program should be rejected');
      assert.ok(r.errors.length > 0, 'no error was reported');
      assert.strictEqual(r.errors[0].kind, EXPECTED_ERROR[topic(file)]);
      assert.ok(r.errors[0].line > 0, 'error without a line number');
    }, language);
  }
}

// the optimizer itself, on code that exercises every rule (C is used because every build has it)
test('optimizer: folds constants, removes dead branches, keeps loops', async () => {
  const src = [
    '#include <stdio.h>',
    'int main(void) {',
    '    int a = 2 * 3 + 4;',
    '    int b = a + 0;',
    '    int i = 0;',
    '    while (i < 3) {',
    '        i = i + 1;',
    '    }',
    '    if (1 > 2) {',
    '        printf("%d\\n", 111);',
    '    } else {',
    '        printf("%d\\n", b);',
    '    }',
    '    printf("%d\\n", i);',
    '    return 0;',
    '}',
  ].join('\n');
  const r = await service.compile('c', src);
  assert.strictEqual(r.ok, true, JSON.stringify(r));
  assert.ok(!/111/.test(r.phases.optimized), 'dead branch is still there');
  assert.ok(/while|L1:/.test(r.phases.optimized) || /goto/.test(r.phases.optimized), 'the loop disappeared');
  assert.strictEqual(r.output, '10\n3\n');
  assert.strictEqual(runTac(r.phases.tac, r.phases.symbols, 'c').output, '10\n3\n');
}, 'c');

// regression tests: programs that once made the optimizer change the result
const REGRESSION = [
  {
    name: 'nested loops, bool flag, std::cout',
    language: 'cpp',
    expected: '206\n1\n',
    code: [
      '#include <iostream>', 'int main() {', '  int n = 0; int total = 0; bool flag = true;',
      '  while (n < 4) {', '    int k = 0;', '    while (k < n) { total = total + k * 2; k = k + 1; }',
      '    if (flag && n % 2 == 0) { total = total + 100; } else { total = total - 1; }',
      '    flag = !flag;', '    n = n + 1;', '  }', '  std::cout << total << std::endl;',
      '  std::cout << flag << std::endl;', '  return 0;', '}'
    ]
  },
  {
    name: 'float variable holding a whole number',
    language: 'cpp',
    expected: '6\n0.5\n3\n3.5\n',
    code: [
      'using namespace std;', 'int main() {', '  int x = 5; x = x * 1 + 0; int y = x;',
      '  if (x == 5) { y = y + 1; }', '  float f = 1; f = f / 2;',
      '  cout << y << endl; cout << f << endl; cout << 7 / 2 << endl; cout << 7.0 / 2 << endl;',
      '  while (false) { cout << 999 << endl; }', '  return 0;', '}'
    ]
  },
  {
    name: 'constant folded, then reassigned inside a loop',
    language: 'java',
    expected: '17\ntrue\n2\n',
    code: [
      'public class Main { public static void main(String[] args) {',
      '  int a = 3; int b = 4; boolean ok = a < b || b == 0;',
      '  if (ok) { a = a + b; } else { a = 0; }',
      '  int i = 0;', '  while (i < 3) { if (i == 1) { a = a + 10; } i = i + 1; }',
      '  System.out.println(a); System.out.println(ok); System.out.println(10 % 4);', '}}'
    ]
  },
];

for (const r of REGRESSION) {
  test(`regression: ${r.name}`, async () => {
    const result = await service.compile(r.language, r.code.join('\n'));
    assert.strictEqual(result.ok, true, JSON.stringify(result.errors));
    assert.strictEqual(result.output, r.expected, 'output of the optimized code');
    assert.strictEqual(runTac(result.phases.tac, result.phases.symbols, r.language).output, r.expected, 'output of the plain TAC');
    assert.ok(!/= *$/m.test(result.phases.optimized), 'an instruction lost its right-hand side');
  }, r.language);
}

test('interpreter: integer division, float widening, step limit', () => {
  const sym = 'Name Type Scope Level Line TAC name\nf float 1 1 1 f\nn int 1 1 2 n';
  assert.strictEqual(runTac('n = 7 / 2\nprint n', sym, 'c').output, '3\n');
  assert.strictEqual(runTac('f = 5\nt1 = f / 2\nprint t1', sym, 'c').output, '2.5\n');
  assert.ok(runTac('L1:\ngoto L1', sym, 'c').error.includes('too many steps'));
  assert.ok(runTac('n = 1 / 0', sym, 'c').error.includes('Division by zero'));
  assert.ok(runTac('t1 = 1.0 / 0', sym, 'c').error.includes('Division by zero'));
  assert.ok(runTac('goto MISSING', sym, 'c').error.includes('Unknown label'));
  assert.ok(runTac('print missing', sym, 'c').error.includes('Unknown variable'));
  const inputSymbols = 'Name Type Scope Level Line TAC name\nage int 1 1 1 age\nscore float 1 1 2 score';
  assert.deepStrictEqual(runTac('read age\nprintf 4167653A2025640A age', inputSymbols, 'c', '20'),
    { output: 'Age: 20\n', error: null });
  assert.deepStrictEqual(runTac('printstr 456E7465723A20\nread age\nwrite age\nprintstr 0A', inputSymbols, 'cpp', '7'),
    { output: 'Enter: 7\n', error: null });
  assert.ok(runTac('read age', inputSymbols, 'cpp', '').error.includes('Not enough input values'));
  assert.ok(runTac('read age', inputSymbols, 'cpp', 'oops').error.includes('Invalid integer input'));
});

test('HTTP API: health, validation, compile, static files', async () => {
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  const base = `http://127.0.0.1:${server.address().port}`;
  const post = (body) => fetch(`${base}/api/compile`, {
    method: 'POST',
    body: typeof body === 'string' ? body : JSON.stringify(body)
  });

  try {
    const health = await (await fetch(`${base}/api/health`)).json();
    assert.deepStrictEqual(Object.keys(health).sort(), ['c', 'cpp', 'java']);

    assert.strictEqual((await fetch(`${base}/`)).status, 200);
    assert.strictEqual((await fetch(`${base}/script.js`)).status, 200);
    assert.strictEqual((await fetch(`${base}/nothing.html`)).status, 404);
    assert.strictEqual((await fetch(`${base}/package.json`)).status, 404);

    assert.strictEqual((await post({ language: 'cobol', code: 'x' })).status, 400);
    assert.strictEqual((await post({ language: 'c', code: '   ' })).status, 400);
    assert.strictEqual((await post('not json')).status, 400);

    if (built.c) {
      const code = fs.readFileSync(path.join(COMPILER_DIR, 'c', 'tests', 'valid', 'valid_while.c'), 'utf8');
      const res = await post({ language: 'c', code });
      assert.strictEqual(res.status, 200);
      const body = await res.json();
      assert.strictEqual(body.ok, true);
      assert.strictEqual(body.output, '15\n');
    }
  } finally {
    server.close();
  }
});

(async () => {
  let passed = 0, failed = 0, skipped = 0;

  for (const c of cases) {
    if (c.language && !built[c.language]) {
      skipped++;
      console.log(`SKIP  ${c.name}   (${c.language} compiler not built)`);
      continue;
    }

    try {
      await c.fn();
      passed++;
      console.log(`PASS  ${c.name}`);
    } catch (e) {
      failed++;
      console.log(`FAIL  ${c.name}\n      ${String(e.message).split('\n').slice(0, 3).join('\n      ')}`);
    }
  }

  console.log(`\n${passed} passed, ${failed} failed, ${skipped} skipped`);
  process.exit(failed === 0 ? 0 : 1);
})();