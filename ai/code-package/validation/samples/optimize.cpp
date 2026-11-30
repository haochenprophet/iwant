// optimize.cpp - AST optimization sample (P59)
int x = 2 + 3;
int y = x * 1;
if (1) {
	x = x + 0;
} else {
	x = 9;
}
return x;
