# make windows | make linux | make clean
MINGW ?= x86_64-w64-mingw32-

all: linux windows
linux: build/tenger
windows: build/Tenger.scr

build/tenger: linux/tenger_linux.c common/*.h
	mkdir -p build
	$(CC) -O2 -Wall -o $@ linux/tenger_linux.c -lX11 -lGL -lm

build/Tenger.scr: windows/* common/*.h
	mkdir -p build
	cd windows && $(MINGW)windres -c 65001 tenger.rc -O coff -o ../build/res.o
	$(MINGW)gcc -O2 -Wall -Wno-cast-function-type -mwindows -static -s -o $@ windows/tenger_win.c build/res.o -lopengl32 -lgdi32 -lcomctl32 -ladvapi32

clean:
	rm -rf build
.PHONY: all linux windows clean
