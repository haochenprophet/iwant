use std::fmt;
struct Greeter { count: i32 }
impl Greeter {
    fn new(n: i32) -> Self { Self { count: n } }
    fn add(&self, a: i32, b: i32) -> i32 {
        let mut sum = a + b;
        if sum > 10 { return sum; }
        sum = 0;
        sum
    }
}
fn main() {
    let g = Greeter::new(2);
    println!("{}", g.add(1, 2));
}
