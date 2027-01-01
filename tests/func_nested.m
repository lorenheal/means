the globalvar is 100.
TO outer THE x is 0 MEANS TO DO
	the local is 10.
	TO inner the y is 1 MEANS TO DO
		To outer the x is 0 means to do
			the x is the x minus 1.
			print "reached the inner outer" and the x.
			return the x.
		done.
		print the globalvar.
		return outer the y.
	DONE.
	TO dinner  MEANS TO return "dinner".
	inner length dinner.
	the local is the local plus the x.
	return the local.
DONE.
print outer 33.
 # outer runs, sets local to 10, then runs inner printing 100 
 # inner takes length "dinner", 6, hands it to inner-outer, print ... 5.
 # outer adds the local and its single argument, returning 43.
#100
#reached the inner outer 5
#43
