class Point {
	int x;
}
Point p = new Point();
p.x = 3;
if (p instanceof Point) print("point");
if (p instanceof int) print("no");
print(p.x);
