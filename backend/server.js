const fs = require('fs');
const http = require('http');
const path = require('path');
const routes = require('./routes/compile');
const service = require('./services/compilerService');

const FRONTEND_DIR = path.join(__dirname, '..', 'frontend');
const HOST = process.env.HOST || '127.0.0.1';
const PORT = Number(process.env.PORT) || 3000;
const MIME = { '.html': 'text/html; charset=utf-8', '.css': 'text/css', '.js': 'text/javascript' };

function serveStatic(req, res, url) {
  let relative;
  try {
    relative = url.pathname === '/' ? 'index.html' : decodeURIComponent(url.pathname).replace(/^\/+/, '');
  } catch (_) {
    res.writeHead(400);
    return res.end('Bad request');
  }
  const file = path.resolve(FRONTEND_DIR, relative);
  if (!file.startsWith(FRONTEND_DIR + path.sep)) {       // blocks ../ tricks
    res.writeHead(403);
    return res.end('Forbidden');
  }
  fs.readFile(file, (err, data) => {
    if (err) { res.writeHead(404); return res.end('Not found'); }
    res.writeHead(200, { 'Content-Type': MIME[path.extname(file)] || 'application/octet-stream' });
    res.end(data);
  });
}

const server = http.createServer((req, res) => {
  const url = new URL(req.url, 'http://localhost');
  if (routes.handle(req, res, url)) return;
  if (req.method === 'GET') return serveStatic(req, res, url);
  res.writeHead(405);
  res.end('Method not allowed');
});

if (require.main === module) {
  server.listen(PORT, HOST, () => {
    console.log(`Compiler server running at http://${HOST}:${PORT}`);
    const built = service.availability();
    for (const language of service.LANGUAGES)
      console.log(`  ${language.padEnd(4)} compiler: ${built[language] ? 'ready' : 'NOT BUILT (run compiler\\' + language + '\\build.bat)'}`);
  });
}

module.exports = { server };
