# The X16 test: "make" builds LORE.PRG, FIGHT.BIN, RULES.BIN, SEEN.BIN, OVER.BIN, OLD.BIN and TITLE.BIN (it needs cc65), "make GAME=/path/to/the/CD" also the files
# it needs, of your own copy of the game (Python 3 with numpy), all into OUT.
CL65 ?= cl65
PYTHON ?= python3
OUT ?= build
CFLAGS = -t cx16 -C farm.cfg -Oirs

LORE.PRG: main.c fight.c rules.c magic.c farm.cfg test.h fx.s sound.s
	$(CL65) $(CFLAGS) $(FLAGS) -o $@ main.c fx.s sound.s
	rm -f main.o fx.o sound.o

ifdef GAME
files: LORE.PRG
	$(PYTHON) convert.py "$(GAME)" "$(OUT)"

.DEFAULT_GOAL := files
endif

.PHONY: files
