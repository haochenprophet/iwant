import { readFile } from "fs";
interface Named { name: string; }
class Greeter implements Named {
  name: string = "greeter";
  constructor(private count: number = 0) {}
  add(a: number, b: number): number {
    const sum: number = a + b;
    return sum;
  }
}
const greet = (who: string): string => `hi ${who}`;
