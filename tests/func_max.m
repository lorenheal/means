the global is 100.
TO outer THE x is 0 MEANS TO DO
	TO inner the y is 1 MEANS TO DO
		To outer the x is 0 means to do
			the x is the x minus 1.
			print "reached the inner outer" and the x.
		done.
		print the global.
		print the x.
		print the y.
		outer the local.
		print the local.
	DONE.
	TO dinner  MEANS TO return "dinner".
	the local is 10.
	inner .
	the local is the local plus the x.
	return the local.
DONE.
print outer 33.
 # outer runs, sets local to 10, then runs inner printing 10, 100, 33, 1
 # outer adds the local and its single argument, returning 43.
#100
#33
#1
#reached the inner outer 9
#10
#43
