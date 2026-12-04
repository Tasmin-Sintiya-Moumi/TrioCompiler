const fs = require('fs');
const os = require('os');
const path = require('path');

const TEMP_ROOT = path.join(__dirname, '..', 'temp');

const EXTENSION = { c: 'c', cpp: 'cpp', java: 'java' };


function createWorkDir() {
  fs.mkdirSync(TEMP_ROOT, { recursive: true });
  return fs.mkdtempSync(path.join(TEMP_ROOT, 'job-'));
}

function writeSource(dir, language, code) {
  const file = path.join(dir, `Main.${EXTENSION[language]}`);
  fs.writeFileSync(file, code, 'utf8');
  return file;
}

function removeDir(dir) {
  try {
    fs.rmSync(dir, { recursive: true, force: true });
  } catch (e) {
    
  }
}

module.exports = { createWorkDir, writeSource, removeDir, TEMP_ROOT, EXTENSION, tmpdir: os.tmpdir };
