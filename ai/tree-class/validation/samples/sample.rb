# ruby demo
require 'json'
module App
  class Greeter
    attr_accessor :count
    def initialize(n = 0)
      @count = n
    end

    def add(a, b)
      sum = a + b
      if sum > 10
        return sum
      else
        return 0
      end
    end
  end
end
