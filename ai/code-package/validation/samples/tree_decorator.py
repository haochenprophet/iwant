@decorator
def hello(name):
    return name

@cls_decorator
class Demo:
    def add(self, a, b):
        total = a + b
        return total
