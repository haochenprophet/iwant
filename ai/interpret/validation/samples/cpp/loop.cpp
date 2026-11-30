int s = 0;
for (int i = 0; i < 5; i = i + 1) {
	if (i == 2) continue;
	s = s + i;
}
int j = 0;
while (j < 3) {
	j = j + 1;
	if (j == 2) break;
}
print(s);
print(j);
