// enum_decl.cpp - P102: enum declarations for parser/tree coverage
enum class Color { Red, Green, Blue };
enum Mode { Fast, Slow };
enum Flags : int { None, All };
int main() {
	Color c;
	int m = Fast;
	int f = All;
	return 0;
}
