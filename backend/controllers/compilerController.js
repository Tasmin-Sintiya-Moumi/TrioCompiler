const service = require('../services/compilerService');

const MAX_CODE = 100 * 1024;

function send(res, status, body) {
  res.writeHead(status, { 'Content-Type': 'application/json; charset=utf-8' });
  res.end(JSON.stringify(body));
}

// POST /api/compile   body: { "language": "c" | "cpp" | "java", "code": "..." }
async function compile(req, res, rawBody) {
  let body;
  try {
    body = JSON.parse(rawBody);
  } catch (e) {
    return send(res, 400, { ok: false, message: 'The request body must be JSON.' });
  }
  if (!body || !service.LANGUAGES.includes(body.language))
    return send(res, 400, { ok: false, message: `language must be one of: ${service.LANGUAGES.join(', ')}` });
  if (typeof body.code !== 'string' || body.code.trim() === '')
    return send(res, 400, { ok: false, message: 'Please write some code first.' });
  if (body.stdin !== undefined && typeof body.stdin !== 'string')
    return send(res, 400, { ok: false, message: 'stdin must be a string.' });
  if (typeof body.stdin === 'string' && body.stdin.length > MAX_CODE)
    return send(res, 413, { ok: false, message: 'Program input is too long (limit 100 KB).' });
  if (body.code.length > MAX_CODE)
    return send(res, 413, { ok: false, message: 'The code is too long (limit 100 KB).' });

  try {
    const result = await service.compile(body.language, body.code, body.stdin || '');
    return send(res, result.setup ? 503 : 200, result);
  } catch (e) {
    return send(res, 500, { ok: false, message: `Internal error: ${e.message}` });
  }
}

function health(req, res) {
  send(res, 200, service.availability());
}

module.exports = { compile, health };
