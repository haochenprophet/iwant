package demo
import groovy.transform.CompileStatic
@CompileStatic
class Greeter {
    String name
    int count = 0
    Greeter(String name, int count = 0) { this.name = name; this.count = count }
    int add(int a, int b) {
        def sum = a + b
        if (sum > 10) { return sum }
        return 0
    }
}
