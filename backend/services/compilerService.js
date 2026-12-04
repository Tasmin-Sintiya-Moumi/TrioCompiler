const fs = require('fs');
const path = require('path');
const { execFile } = require('child_process');
const fileManager = require('../utils/fileManager');
const { runTac } = require('../utils/tacInterpreter');

const LANGUAGES = ['c', 'cpp', 'java'];
const COMPILER_DIR = path.join(__dirname, '..', '..', 'compiler');
const EXE = process.platform === 'win32' ? '.exe' : '';

function binaryFor(language) {
  return process.env[`${language.toUpperCase()}_COMPILER`] ||
         path.join(COMPILER_DIR, language, 'build', `${language}_compiler${EXE}`);
}

function availability() {
  const result = {};
  for (const language of LANGUAGES) result[language] = fs.existsSync(binaryFor(language));
  return result;
}

const SECTION_KEYS = {
  'Tokens': 'tokens',
  'Abstract Syntax Tree': 'ast',
  'Symbol Table': 'symbols',
  'Three-Address Code': 'tac',
  'Optimized Code': 'optimized',
  'Target Code': 'target',
};

function parseSections(text) {
  const phases = {};
  let key = null;
  let buffer = [];
  const flush = () => { if (key) phases[key] = buffer.join('\n').replace(/\s+$/, ''); };
  for (const line of text.split(/\r?\n/)) {
    const m = /^=== (.+) ===$/.exec(line);
    if (m && SECTION_KEYS[m[1]]) { flush(); key = SECTION_KEYS[m[1]]; buffer = []; }
    else buffer.push(line);
  }
  flush();
  return phases;
}

function parseErrors(text) {
  const errors = [];
  for (const line of text.split(/\r?\n/)) {
    const m = /^(Lexical|Syntax|Semantic) error at line (\d+): (.*)$/.exec(line);
    if (m) errors.push({ kind: m[1], line: Number(m[2]), message: m[3] });
  }
  return errors;
}

function runCompiler(bin, file, cwd) {
  return new Promise((resolve) => {
    execFile(bin, [file], { cwd, timeout: 10000, maxBuffer: 5 * 1024 * 1024, windowsHide: true },
      (error, stdout, stderr) => {
        resolve({
          stdout: stdout || '',
          stderr: stderr || '',
          exitCode: error ? (typeof error.code === 'number' ? error.code : null) : 0,
          failedToStart: !!error && error.code === 'ENOENT',
          timedOut: !!error && error.killed === true,
        });
      });
  });
}

async function compile(language, code, input = '') {
  const bin = binaryFor(language);
  if (!fs.existsSync(bin)) {
    return {
      setup: true,
      message: `The ${language} compiler is not built yet. Run compiler\\${language}\\build.bat (see README.md) and try again.`,
    };
  }

  const dir = fileManager.createWorkDir();
  try {
    const file = fileManager.writeSource(dir, language, code);
    const r = await runCompiler(bin, file, dir);
    if (r.failedToStart) return { setup: true, message: `Could not start ${bin}.` };
    if (r.timedOut) return { language, ok: false, errors: [], phases: {}, output: '', message: 'The compiler took too long and was stopped.' };

    const errors = parseErrors(r.stderr);
    const phases = parseSections(r.stdout);
    const ok = r.exitCode === 0;
    if (!ok && errors.length === 0 && r.exitCode !== 1)
      errors.push({ kind: 'Internal', line: 0, message: r.stderr.trim() || `The compiler stopped with exit code ${r.exitCode}.` });

    let output = '';
    let runError = null;
    if (ok && phases.optimized !== undefined) {
      const run = runTac(phases.optimized, phases.symbols, language, input);
      output = run.output;
      runError = run.error;
    }
    return { language, ok, errors, phases, output, runError };
  } finally {
    fileManager.removeDir(dir);
  }
}

module.exports = { compile, availability, parseSections, parseErrors, binaryFor, LANGUAGES };
