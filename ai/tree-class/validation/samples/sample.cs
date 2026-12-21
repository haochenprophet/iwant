using System;
namespace Demo {
    public class Greeter {
        private int count = 0;
        public Greeter(int n) { this.count = n; }
        public int Add(int a, int b) {
            int sum = a + b;
            if (sum > 10) { return sum; }
            return 0;
        }
    }
}
