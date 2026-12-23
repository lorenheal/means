#!/bin/bash

function edo()
	{
	echo "${*}"
	${*}
	}

MEANSDIR=~/src/means
TESTDIR=${MEANSDIR}/tests
OUTDIR=${MEANSDIR}/output
mkdir -p "$OUTDIR"
for tst in $TESTDIR/*.m ; do
{
flag=""
name=$(basename "${tst%.m}")
cfile=${OUTDIR}/${name}.c
bin=${OUTDIR}/${name}.bin
echo tst:   [$tst] ;
echo name:  [$name] ;
echo cfile: [$cfile] ;
echo bin:   [$bin] ;
rm -f "$cfile" ;
touch "$cfile" ;
cat $tst;
edo "${MEANSDIR}/means" $flags -e c $meansflags -f "${TESTDIR}/${name}.m" -o "$cfile" 2>&1 ;
if [[ -f $cfile ]]; then
edo cc -I"$MEANSDIR" -o "$bin" \
	"$MEANSDIR"/value.o \
	"$MEANSDIR"/mstring.o \
	"$MEANSDIR"/e_builtins.o \
	"$MEANSDIR"/meanslist.o \
	"$MEANSDIR"/help.o \
	"$cfile" 2>&1 
fi ; cat $cfile 
} 
2>&1 
done | xcat  -g 1500x400 -C blue,white,red,cyan 
