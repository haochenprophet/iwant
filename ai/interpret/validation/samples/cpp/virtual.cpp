struct Base { int x; virtual int get() { return 1; } };
struct Derived : public Base { int get() { return 2; } };
Base b;
Derived d;
print(b.get());
print(d.get());
