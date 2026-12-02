the args are 1 and 2 and "three".

the blargs are "Point 1" and "b" and "pt three".

 #number argument defaults to 0
TO show the fid is 0 MEANS TO
DO
	print "s[" and the fid and "]snd" .
DONE.

 #list argument required
TO show the fid is like empty and the x is 0 MEANS TO
DO
	print "s[" and the fid and the x and "]slr" .
DONE.

 # list argument required
TO prove the argue is like 0 MEANS TO
DO
	print "p[" and the argue and "]pnr" .
	return the argue.
DONE.

prove.
#[rmf0:p] prove requires 1 list argument, not 0 arguments.
show.
#s[ 0 ]snd
show empty.
#s[ ]slr
prove empty.
#[rmf0:p] prove requires 1 list argument, not 1 number.
show the args.
#s[ 1 2 three ]slr
show 3.
#s[ 3 ]snd
prove 3.
#p[ 3 ]pnr
show "word".
#[rmf0:p] show requires 1 list argument, not 1 word.
