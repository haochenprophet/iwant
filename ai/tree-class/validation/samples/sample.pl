#!/usr/bin/perl
use strict;
package Greeter;
sub new {
    my ($class, $n) = @_;
    return bless { count => $n }, $class;
}
sub add {
    my ($self, $a, $b) = @_;
    my $sum = $a + $b;
    if ($sum > 10) { return $sum; }
    return 0;
}
1;
