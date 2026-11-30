# py_inline.py - inline suite sample (P38): if x: stmt / else: stmt
def sign(a):
    if a > 0: return 1
    if a < 0:
        return -1
    else: return 0

x = 5
if x > 0: x = x - 1
else: x = 0
