struct Point { int x; };
Point* p = new Point;
p->x = 3;
print(p->x);
delete p;
