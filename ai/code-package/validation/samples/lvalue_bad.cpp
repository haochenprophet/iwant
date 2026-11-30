// lvalue_bad.cpp - semantic negative: assign to function + undeclared target
int f(int a) {
	return a;
}
f = 1;
y = 2;
