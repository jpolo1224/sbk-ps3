#!/usr/bin/perl
# blocks.pl <in.s >out.s: puts a counter at the beginning of every block of what the compiler made (COUNT_BLOCKS=1 bash
# tools/build.sh). ps3/src/runtime.cpp writes the counters to debug/blocks-N.bin, tools/ppe.py turns them into cycles.
use strict; my ($text, $was, $app, $new, $n) = (0, 0, 0, 0, 0);
while (my $l = <STDIN>) {
    if ($l =~ /^#APP/) { $app = 1 } elsif ($l =~ /^#NO_APP/) { $app = 0 }
    if ($l =~ /^\s*\.text/) { ($was, $text, $new) = ($text, 1, 0) }
    elsif ($l =~ /^\s*\.previous/) { ($was, $text) = ($text, $was) }
    elsif ($l =~ /^\s*\.section\s+"?([^",\s]+)/) { ($was, $text, $new) = ($text, $1 =~ /^\.text/ ? 1 : 0, 0) }
    elsif ($l =~ /^\s*\.(data|bss|toc)\b/) { ($was, $text, $new) = ($text, 0, 0) }
    if ($text && !$app) {
        if ($l =~ /^[.\w\$]+:/) { $new = 1 unless $l =~ /^\d+:/ || $l =~ /^\.L(FB|FE|VL|BB|BE|EH|TB|T\d|C\d|EB|EE)/ }
        elsif ($new && $l =~ /^\t[a-z]/) {
            print "\tstd 11,-320(1)\n\tstd 12,-328(1)\n\tlis 11,.LK$n\@ha\n\tlwz 12,.LK$n\@l(11)\n\taddi 12,12,1\n\tstw 12,.LK$n\@l(11)\n\tld 12,-328(1)\n\tld 11,-320(1)\n"; $n++; $new = 0;
        }
        $new = 1 if $l =~ /^\tb(?!l\b|l[+-]?\s|ctrl|lrl)/;
    }
    print $l;
}
print "\t.section blkcnt,\"aw\",\@nobits\n\t.align 2\n"; print ".LK$_:\t.space 4\n" for 0 .. $n - 1;
