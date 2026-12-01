struct A { int a; };
struct B { int b; };
struct C : public A, public B { int c; };
C x;
x.a = 1;
x.b = 2;
x.c = 3;
print(x.a + x.b + x.c);
