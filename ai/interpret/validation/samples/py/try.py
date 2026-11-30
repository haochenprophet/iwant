def f(x):
	try:
		if x < 0:
			raise "negative"
		return x
	except:
		return -1
	finally:
		print("done")

print(f(-1))
print(f(2))

try:
	x = 10
except:
	x = 20
else:
	x = 30
print(x)

assert 1 < 2, "math"
print("assert-ok")
