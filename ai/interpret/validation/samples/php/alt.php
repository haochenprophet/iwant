$a = array(1, 2, 3);
$sum = 0;
foreach ($a as $v):
	$sum = $sum + $v;
endforeach;
if ($sum > 5):
	echo "big";
else:
	echo "small";
endif;
while ($sum > 0):
	$sum = $sum - 1;
endwhile;
echo $sum;
