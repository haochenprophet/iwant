int x = 0;
try {
	throw 1;
	print("no");
} catch {
	x = 2;
} finally {
	x = x + 1;
}
print(x);
