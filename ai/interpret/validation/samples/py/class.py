class Counter:
	def __init__(self, n):
		self.n = n
	def add(self, x):
		self.n = self.n + x
		return self.n
c = Counter(3)
print(c.n)
print(c.add(2))
print(c.n)
