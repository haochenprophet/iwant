package demo;
import java.util.List;
public class Greeter {
    private int count = 0;
    public Greeter(int n) { this.count = n; }
    public int add(int a, int b) {
        int sum = a + b;
        if (sum > 10) { return sum; }
        return 0;
    }
}
