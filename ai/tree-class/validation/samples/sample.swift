import Foundation

@available(iOS 13, *)
class Greeter {
    var count: Int = 0
    init(n: Int = 0) { self.count = n }
    func add(_ a: Int, _ b: Int) -> Int {
        let sum = a + b
        if sum > 10 { return sum }
        return 0
    }
}
