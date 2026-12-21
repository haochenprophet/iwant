package main

import "fmt"

type Greeter struct {
	Name  string
	Count int
}

func (g *Greeter) Add(a int, b int) int {
	sum := a + b
	if sum > 10 {
		return sum
	}
	return 0
}

func main() {
	g := Greeter{Name: "x", Count: 2}
	fmt.Println(g.Add(1, 2))
}
