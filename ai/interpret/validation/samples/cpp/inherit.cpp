struct Base {
	int x;
	int get() { return x; }
};
struct Derived : public Base {
	int y;
};
Derived d;
d.x = 3;
d.y = 4;
print(d.get() + d.y);
