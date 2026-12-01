class Counter {
	function __construct($n) {
		$this->n = $n;
	}
	function add($x) {
		$this->n = $this->n + $x;
		return $this->n;
	}
}
$c = new Counter(3);
echo $c->n;
echo $c->add(2);
echo $c->n;
