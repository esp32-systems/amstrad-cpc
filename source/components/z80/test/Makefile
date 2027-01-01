# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Tests how long each of the Z80's instructions takes, in an Amstrad.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

test: build/z80test
	build/z80test

build/z80test: z80test.c $(wildcard ../src/*.[ch] ../include/*.h)
	mkdir -p build
	$(CC) -O2 -Wall -Werror -DRUNTIME -I../include -I../src -I../../../shared/systems/common/include -o $@ z80test.c ../src/z80.c

#
#       ZEXDOC, if there is a copy (ZEX is the file) : its 67 tests, as many at once as there are processors.
#
ZEX = ../../../../disks/z80/zexdoc.com
zex: build/zex
	seq 0 66 | xargs -P $$(nproc) -I{} build/zex $(ZEX) {} | sort -n | tee build/zex.log
	test $$(grep -c "OK" build/zex.log) = 67

build/zex: zex.c $(wildcard ../src/*.[ch] ../include/*.h)
	mkdir -p build
	$(CC) -O2 -Wall -Werror -DRUNTIME -I../include -I../src -I../../../shared/systems/common/include -o $@ zex.c ../src/z80.c

clean:
	rm -rf build

.PHONY: test zex clean
