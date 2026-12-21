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
tst=$1
name=$(basename "${tst%.m}")
cfile=${OUTDIR}/${name}.c
bin=${OUTDIR}/${name}.bin
echo tst:   [$tst]
echo name:  [$name]
echo cfile: [$cfile]
echo bin:   [$bin]
rm -f "$cfile"
touch "$cfile"
{
edo "${MEANSDIR}/means" -e c $meansflags -f "${TESTDIR}/${name}.m" -o "$cfile" 2>&1 ;
if [[ -f $cfile ]]; then
edo cc -I"$MEANSDIR" -o "$bin" \
	"$MEANSDIR"/value.o \
	"$MEANSDIR"/mstring.o \
	"$MEANSDIR"/e_builtins.o \
	"$MEANSDIR"/meanslist.o \
	"$MEANSDIR"/help.o \
	"$cfile" 2>&1 
fi
} 2>&1 | xcat ${TESTDIR}/${tst}.m - $cfile -C blue,white,red,cyan 
