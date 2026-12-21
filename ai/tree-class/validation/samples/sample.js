// js demo
import fs from "fs";
class Greeter {
  constructor(n = 0) { this.count = n; }
  add(a, b) { const sum = a + b; return sum; }
}
const greet = (name) => { console.log(`hi ${name}`); };
function main() { let g = new Greeter(2); return g.add(1, 2); }
