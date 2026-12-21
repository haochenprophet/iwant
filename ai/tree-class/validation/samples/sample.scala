package demo
import scala.collection.mutable
class Greeter(val name: String, var count: Int = 0) {
  def add(a: Int, b: Int): Int = {
    val sum = a + b
    if (sum > 10) sum else 0
  }
}
object Main {
  def main(args: Array[String]): Unit = {
    val g = new Greeter("x", 2)
    println(g.add(1, 2))
  }
}
