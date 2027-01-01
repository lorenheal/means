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
flags=$2
name=$(basename "${tst%.m}")
cfile=${OUTDIR}/${name}.c
bin=${OUTDIR}/${name}.bin
{
echo tst:   [$tst] ;
echo name:  [$name] ;
echo cfile: [$cfile] ;
echo bin:   [$bin] ;
edo rm -f "$cfile" "$bin" ;
edo touch "$cfile" ;
edo "${MEANSDIR}/means" $flags -e c $meansflags -f "${TESTDIR}/${name}.m" -o "$cfile" 2>&1 ;
if [[ -f $cfile ]]; then
astyle "$cfile" ;
edo cc -I"$MEANSDIR" -o "$bin" \
	"$MEANSDIR"/value.o \
	"$MEANSDIR"/mstring.o \
	"$MEANSDIR"/merror.o \
	"$MEANSDIR"/e_builtins.o \
	"$MEANSDIR"/meanslist.o \
	"$MEANSDIR"/help.o \
	"$cfile" 2>&1 ; 
	[ -f $bin ] && edo "$bin"
fi
} 2>&1 | xcat ${TESTDIR}/${tst}.m - $cfile  -g 1500x400 -C blue,white,red,cyan 
