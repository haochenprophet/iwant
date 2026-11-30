# py_good.py - Python indentation grammar positive sample (P33)
def add(a, b):
    return a + b

x = add(1, 2)
if x > 3:
    while x > 0:
        x = x - 1
elif x < 0:
    x = 0
else:
    pass
items = 3
for i in items:
    x = x + i
