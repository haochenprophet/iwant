// loop_break.cpp - break / continue inside for loop (P24)
int s = 0;
for (int i = 0; i < 10; i = i + 1) {
	if (i > 5) {
		break;
	}
	if (i == 3) {
		continue;
	}
	s = s + i;
}
return s;
