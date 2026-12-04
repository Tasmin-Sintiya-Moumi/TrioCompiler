const controller = require('../controllers/compilerController');

const MAX_BODY = 200 * 1024;

function readBody(req) {
  return new Promise((resolve, reject) => {
    const chunks = [];
    let size = 0;
    let tooLarge = false;
    req.on('data', (chunk) => {
      size += chunk.length;
      if (size > MAX_BODY) {
        tooLarge = true;
        chunks.length = 0;
        return;
      }
      if (!tooLarge) chunks.push(chunk);
    });
    req.on('end', () => {
      if (tooLarge) reject(new Error('too large'));
      else resolve(Buffer.concat(chunks).toString('utf8'));
    });
    req.on('error', reject);
  });
}

function handle(req, res, url) {
  if (req.method === 'GET' && url.pathname === '/api/health') {
    controller.health(req, res);
    return true;
  }
  if (req.method === 'POST' && url.pathname === '/api/compile') {
    readBody(req)
      .then((body) => controller.compile(req, res, body))
      .catch(() => { res.writeHead(413); res.end('Request too large'); });
    return true;
  }
  return false;
}

module.exports = { handle };
