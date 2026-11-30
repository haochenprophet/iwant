int outside = 2 + 3;

// P77: only lines 4-6 may be optimized when CODE_OPT_RANGE=4:6
int inside()
{
	int x = 4 + 5;
	return x;
}
