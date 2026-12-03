// ai/object-factory/dep_graph.js
// Round 031: cross-package dependency census (strict class definitions).
// Usage: node dep_graph.js [srcRoot]
const fs = require('node:fs');
const path = require('node:path');
const root = process.argv[2] || 'E:/github/iwant/src';
const files = [];
(function walk(d) {
  for (const e of fs.readdirSync(d, { withFileTypes: true })) {
    const p = path.join(d, e.name);
    if (e.isDirectory()) walk(p);
    else if (/\.(h|cpp)$/.test(e.name)) files.push(p);
  }
})(root);
const rel = (p) => path.relative(root, p).split(path.sep);
const pkgOfFile = (p) => { const r = rel(p); return r.length > 1 ? r[0] : '.'; };

const classPkg = new Map();
for (const f of files.filter(f => f.endsWith('.h'))) {
  const s = fs.readFileSync(f, 'utf8');
  const re = /\bclass\s+(C\w+)\s*(?::|\{)/g;
  let m;
  while ((m = re.exec(s))) if (!classPkg.has(m[1])) classPkg.set(m[1], pkgOfFile(f));
}

const edges = new Map(), pkgIn = new Map(), pkgOut = new Map(), sample = new Map();
for (const f of files.filter(f => f.endsWith('.cpp'))) {
  const from = pkgOfFile(f);
  const s = fs.readFileSync(f, 'utf8');
  const ids = new Set(); const re = /\bC[A-Za-z0-9_]+\b/g; let m;
  while ((m = re.exec(s))) ids.add(m[0]);
  for (const id of ids) {
    const to = classPkg.get(id);
    if (!to || to === from) continue;
    const key = from + '->' + to;
    edges.set(key, (edges.get(key) || 0) + 1);
    pkgIn.set(to, (pkgIn.get(to) || 0) + 1);
    pkgOut.set(from, (pkgOut.get(from) || 0) + 1);
    if (!sample.has(key)) sample.set(key, rel(f).join('/') + ':' + id);
  }
}
const top = [...edges.entries()].sort((a, b) => b[1] - a[1]);
console.log('classes(def):', classPkg.size, 'edges:', edges.size,
  'pkgs:', new Set([...pkgIn.keys(), ...pkgOut.keys()]).size);
for (const [k, v] of top) console.log(String(v).padStart(3), k.padEnd(28), sample.get(k));
console.log('hubs:', [...pkgIn.entries()].sort((a, b) => b[1] - a[1]).map(([p, n]) => p + ':' + n).join(', '));
console.log('out :', [...pkgOut.entries()].sort((a, b) => b[1] - a[1]).map(([p, n]) => p + ':' + n).join(', '));
fs.writeFileSync(path.join(path.dirname(root.replace(/[\\/]src$/, '')), 'ai', 'object-factory', 'dependency_edges.json'),
  JSON.stringify({ classes: classPkg.size, edges: top }, null, 2));
