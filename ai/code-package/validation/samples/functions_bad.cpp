// functions_bad.cpp - semantic negative: call arity mismatch + unknown function
int f(int a) {
	return a;
}
int x = f(1, 2);
g(1);
