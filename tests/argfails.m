the args are 1 and 2 and "three".

the blargs are "Point 1" and "b" and "pt three".

 #number argument defaults to 0
TO show the fid is 0 MEANS TO
DO
	print "snd[" and the fid and "]" .
DONE.

 #list argument required
TO show the x is 0 and the fid is like empty MEANS TO
DO
	print "slr[" and the fid and the x and "]" .
DONE.

 # list argument required
TO prove the argue is like 0 MEANS TO
DO
	print "pnr[" and the argue and "]" .
	return the argue.
DONE.

prove.
#[rmf:p] prove requires 1 number argument, not 0 arguments
show.
#snd[ 0 ]
show empty.
#[rmf:p] show requires 1 number argument, not 1 list
prove empty.
#[rmf:p] prove requires 1 number argument, not 1 list
show the args.
#[rmf:p] show requires 1 number argument, not 1 list
show 3.
#snd[ 3 ]
prove 3.
#pnr[ 3 ]
show "word".
#[rmf:p] show requires 1 number argument, not 1 word
show 1 and the args.
#slr[ 1 2 three 1 ]
