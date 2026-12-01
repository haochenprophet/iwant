struct Counter {
	int n;
	int add(int x) {
		n = n + x;
		return n;
	}
};
Counter c;
print(c.n);
print(c.add(3));
print(c.add(4));
print(c.n);
