#include <stdio.h>
struct Point { int x; int y; };
static int add(int a, int b) {
    return a + b;
}
int main(void) {
    struct Point p = { 1, 2 };
    if (p.x > 0) { return add(p.x, p.y); }
    return 0;
}
