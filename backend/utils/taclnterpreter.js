
const MAX_STEPS = 200000;
const MAX_OUTPUT = 100 * 1024;

const int = (v) => ({ t: 'int', v: v | 0 });
const float = (v) => ({ t: 'float', v });
const bool = (v) => ({ t: 'bool', v: !!v });

function parseLiteral(word) {
  if (word === 'true') return bool(true);
  if (word === 'false') return bool(false);
  if (/^-?\d+$/.test(word)) return int(parseInt(word, 10));
  if (/^-?\d+\.\d+(e[+-]?\d+)?$/i.test(word)) return float(parseFloat(word));
  return null;
}

function parseTypes(symbolsText) {
  const types = {};
  for (const line of (symbolsText || '').split('\n').slice(1)) {
    const parts = line.trim().split(/\s+/);
    if (parts.length >= 6) types[parts[5]] = parts[1];
  }
  return types;
}

function formatValue(value, language) {
  if (value.t === 'int') return String(value.v);
  if (value.t === 'bool') return language === 'java' ? String(value.v) : (value.v ? '1' : '0');
  return Number.isInteger(value.v) ? value.v.toFixed(1) : String(value.v);
}

function arithmetic(op, a, b) {
  const bothInt = a.t === 'int' && b.t === 'int';
  if (a.t === 'bool' || b.t === 'bool') {
    if (op === '&&') return bool(a.v && b.v);
    if (op === '||') return bool(a.v || b.v);
    if (op === '==') return bool(a.v === b.v);
    if (op === '!=') return bool(a.v !== b.v);
    throw new Error(`Cannot apply ${op} to a bool`);
  }
  switch (op) {
    case '+': return bothInt ? int(a.v + b.v) : float(a.v + b.v);
    case '-': return bothInt ? int(a.v - b.v) : float(a.v - b.v);
    case '*': return bothInt ? int(Math.imul(a.v, b.v)) : float(a.v * b.v);
    case '/':
      if (bothInt) {
        if (b.v === 0) throw new Error('Division by zero');
        return int(Math.trunc(a.v / b.v));
      }
      if (b.v === 0) throw new Error('Division by zero');
      return float(a.v / b.v);
    case '%':
      if (b.v === 0) throw new Error('Division by zero');
      return bothInt ? int(a.v % b.v) : float(a.v % b.v);
    case '<': return bool(a.v < b.v);
    case '>': return bool(a.v > b.v);
    case '<=': return bool(a.v <= b.v);
    case '>=': return bool(a.v >= b.v);
    case '==': return bool(a.v === b.v);
    case '!=': return bool(a.v !== b.v);
    default: throw new Error(`Unknown operator ${op}`);
  }
}

function runTac(tacText, symbolsText, language, inputText = '') {
  const types = parseTypes(symbolsText);
  const lines = (tacText || '').split('\n').map((l) => l.trim()).filter(Boolean);
  const labels = {};
  lines.forEach((line, i) => {
    if (/^\S+:$/.test(line)) labels[line.slice(0, -1)] = i;
  });

  const vars = {};
  const inputTokens = String(inputText || '').match(/\S+/g) || [];
  let inputIndex = 0;

  const read = (word) => {
    if (!word) throw new Error('Missing value in TAC instruction');
    const lit = parseLiteral(word);
    if (lit !== null) return lit;
    if (Object.prototype.hasOwnProperty.call(vars, word)) return vars[word];
    if (!Object.prototype.hasOwnProperty.call(types, word))
      throw new Error(`Unknown variable or literal: ${word}`);
    return types[word] === 'float' ? float(0) : types[word] === 'bool' ? bool(false) : int(0);
  };

  const store = (name, value) => {
    vars[name] = types[name] === 'float' && value.t === 'int' ? float(value.v) : value;
  };

  let output = '';
  let pc = 0;
  let steps = 0;

  try {
    while (pc < lines.length) {
      if (++steps > MAX_STEPS) throw new Error('Stopped: too many steps (is there an endless loop?)');

      const w = lines[pc].split(/\s+/);
      pc++;

      if (w.length === 1 && w[0].endsWith(':')) continue;

      if (w[0] === 'goto') {
        if (!Object.prototype.hasOwnProperty.call(labels, w[1])) throw new Error(`Unknown label: ${w[1]}`);
        pc = labels[w[1]];
        continue;
      }

      if (w[0] === 'ifFalse') {
        if (w.length !== 4 || w[2] !== 'goto') throw new Error(`Invalid conditional jump: ${lines[pc - 1]}`);
        if (!Object.prototype.hasOwnProperty.call(labels, w[3])) throw new Error(`Unknown label: ${w[3]}`);
        if (!read(w[1]).v) pc = labels[w[3]];
        continue;
      }

      if (w[0] === 'print' || w[0] === 'write') {
        output += formatValue(read(w[1]), language);
        if (w[0] === 'print') output += '\n';
        if (output.length > MAX_OUTPUT) throw new Error('Stopped: too much output');
        continue;
      }

      if (w[0] === 'println') {
        output += '\n';
        continue;
      }

      if (w[0] === 'printstr') {
        const hex = w[1] || '';
        if (hex.length % 2 || !/^[0-9a-f]*$/i.test(hex)) throw new Error('Invalid string output instruction');
        output += Buffer.from(hex, 'hex').toString('utf8');
        if (output.length > MAX_OUTPUT) throw new Error('Stopped: too much output');
        continue;
      }

      if (w[0] === 'read') {
        const name = w[1];
        if (!name || !Object.prototype.hasOwnProperty.call(types, name))
          throw new Error(`Input target is not a declared variable: ${name || '(missing)'}`);

        if (inputIndex >= inputTokens.length)
          throw new Error(`Not enough input values: expected a value for '${name}'`);

        const token = inputTokens[inputIndex++];

        if (types[name] === 'int') {
          if (!/^[+-]?\d+$/.test(token)) throw new Error(`Invalid integer input '${token}' for '${name}'`);
          store(name, int(Number(token)));
        } else if (types[name] === 'float') {
          if (!/^[+-]?(?:\d+\.?\d*|\.\d+)(?:e[+-]?\d+)?$/i.test(token))
            throw new Error(`Invalid numeric input '${token}' for '${name}'`);
          store(name, float(Number(token)));
        } else if (types[name] === 'bool') {
          if (!/^(true|false|0|1)$/i.test(token))
            throw new Error(`Invalid boolean input '${token}' for '${name}'`);
          store(name, bool(token.toLowerCase() === 'true' || token === '1'));
        }
        continue;
      }

      if (w[0] === 'printf') {
        if (!w[1] || !/^(?:[0-9a-f]{2})*$/i.test(w[1]))
          throw new Error('Invalid printf instruction');

        const fmt = Buffer.from(w[1], 'hex').toString('utf8');
        let argIndex = 2;

        for (let i = 0; i < fmt.length; i++) {
          if (fmt[i] !== '%') {
            output += fmt[i];
            continue;
          }

          if (fmt[i + 1] === '%') {
            output += '%';
            i++;
            continue;
          }

          let spec = fmt[++i];
          if (spec === 'l' && fmt[i + 1] === 'f') spec = fmt[++i];

          if (!['d', 'i', 'f', 'c'].includes(spec))
            throw new Error(`Unsupported printf format %${spec}`);

          if (argIndex >= w.length) throw new Error('Not enough arguments for printf');

          const value = read(w[argIndex++]);

          if (spec === 'd' || spec === 'i') output += String(Math.trunc(value.v));
          else if (spec === 'f') output += Number(value.v).toFixed(6);
          else output += String.fromCharCode(Number(value.v) & 255);
        }

        if (argIndex !== w.length) throw new Error('Too many arguments for printf');
        if (output.length > MAX_OUTPUT) throw new Error('Stopped: too much output');
        continue;
      }

      if (w[1] === '=') {
        if (w.length === 3 && w[2][0] === '!' && w[2].length > 1)
          store(w[0], bool(!read(w[2].slice(1)).v));
        else if (w.length === 3)
          store(w[0], read(w[2]));
        else if (w.length === 5)
          store(w[0], arithmetic(w[3], read(w[2]), read(w[4])));
        else
          throw new Error(`Invalid assignment: ${lines[pc - 1]}`);
        continue;
      }

      throw new Error(`Unknown TAC instruction: ${lines[pc - 1]}`);
    }

    return { output, error: null };
  } catch (e) {
    return { output, error: e.message };
  }
}

module.exports = { runTac };
