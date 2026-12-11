# Builds the 32-bit and 64-bit plugin DLLs with MinGW-w64.
#
#   make          build build/x64 and build/x86 DLLs
#   make test     run the self-test of the cleaning rules (native compiler)
#   make dist     build, test, and create the release zips in dist/
#   make clean

NAME    := InvisibleCharacterCleaner
VERSION := $(shell awk '/define ICC_VERSION_STR/ {gsub(/"/, "", $$3); print $$3}' src/version.h)

X64 := x86_64-w64-mingw32
X86 := i686-w64-mingw32
CXXFLAGS := -O2 -Wall -shared -static -s

SOURCES := src/$(NAME).cpp src/$(NAME).rc src/version.h

.PHONY: all test dist clean print-version

all: build/x64/$(NAME).dll build/x86/$(NAME).dll

build/x64/$(NAME).dll: $(SOURCES)
	mkdir -p build/x64
	$(X64)-windres -I src -O coff -o build/x64/version.o src/$(NAME).rc
	$(X64)-g++ $(CXXFLAGS) -o $@ src/$(NAME).cpp build/x64/version.o

build/x86/$(NAME).dll: $(SOURCES)
	mkdir -p build/x86
	$(X86)-windres -I src -O coff -o build/x86/version.o src/$(NAME).rc
	$(X86)-g++ $(CXXFLAGS) -o $@ src/$(NAME).cpp build/x86/version.o

test:
	mkdir -p build
	g++ -Wall -DICC_TEST -o build/selftest src/$(NAME).cpp
	./build/selftest

# Release assets:
#   <name>_v<version>_x64.zip / _x86.zip  contain <name>/<name>.dll, so the folder
#                                         can be dropped straight into plugins/
#   <name>_v<version>.zip                 both builds plus install.bat
dist: all test
	rm -rf dist
	mkdir -p dist/stage/x64/$(NAME) dist/stage/x86/$(NAME)
	cp build/x64/$(NAME).dll dist/stage/x64/$(NAME)/
	cp build/x86/$(NAME).dll dist/stage/x86/$(NAME)/
	cd dist/stage/x64 && zip -r ../../$(NAME)_v$(VERSION)_x64.zip $(NAME)
	cd dist/stage/x86 && zip -r ../../$(NAME)_v$(VERSION)_x86.zip $(NAME)
	mkdir -p dist/stage/both/$(NAME)/x64 dist/stage/both/$(NAME)/x86
	cp build/x64/$(NAME).dll dist/stage/both/$(NAME)/x64/
	cp build/x86/$(NAME).dll dist/stage/both/$(NAME)/x86/
	cp scripts/install.bat README.md LICENSE dist/stage/both/$(NAME)/
	cd dist/stage/both && zip -r ../../$(NAME)_v$(VERSION).zip $(NAME)
	rm -rf dist/stage
	cd dist && sha256sum *.zip > SHA256SUMS.txt

print-version:
	@echo $(VERSION)

clean:
	rm -rf build dist
