# R demo
library(stats)
add <- function(a, b) {
  total <- a + b
  if (total > 10) {
    return(total)
  }
  return(0)
}
greeter <- list(name = "x", count = 2)
print(add(1, 2))
