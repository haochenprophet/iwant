<?php
namespace Demo;
use DateTime;
class Greeter {
    private $count = 0;
    public function __construct($n = 0) { $this->count = $n; }
    public function add($a, $b) {
        $sum = $a + $b;
        if ($sum > 10) { return $sum; }
        return 0;
    }
}
