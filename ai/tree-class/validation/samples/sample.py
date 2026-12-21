# python demo
"""module doc"""
import os
from pathlib import Path

class Greeter:
    def __init__(self, n: int = 0):
        self.count = n

    def add(self, a, b):
        total = a + b
        if total > 10:
            return total
        else:
            return 0

def main():
    g = Greeter(2)
    print(g.add(1, 2))
