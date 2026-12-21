#include <iostream>
// demo class
namespace app {
class Greeter {
public:
    int count = 0;
    Greeter(int n) : count(n) {}
    ~Greeter() {}
    int add(int a, int b) {
        int sum = a + b;
        if (sum > 10) {
            return sum;
        } else {
            return 0;
        }
    }
};
int main() {
    Greeter g(2);
    return g.add(1, 2);
}
}
