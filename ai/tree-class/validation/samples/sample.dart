import 'dart:io';
class Greeter {
  final String name;
  int count = 0;
  Greeter(this.name, [this.count = 0]);
  int add(int a, int b) {
    final sum = a + b;
    if (sum > 10) { return sum; }
    return 0;
  }
}
void main() {
  final g = Greeter('x', 2);
  stdout.writeln(g.add(1, 2));
}
