package demo
import kotlin.math.max
data class Greeter(val name: String, var count: Int = 0) {
    fun add(a: Int, b: Int): Int {
        val sum = a + b
        return if (sum > 10) sum else 0
    }
}
fun main() {
    val g = Greeter("x", 2)
    println(g.add(1, 2))
}
