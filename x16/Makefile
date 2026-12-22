# The X16 test. Needs cc65 and Python 3, and your own game files:
#   make KFG=.../CAB1.KFG HNM=.../MO/FARM0001.HNM GAM=.../TMP.GAM SOUNDS=.../SOUNDS
CL65 ?= cl65
PYTHON ?= python3
OUT ?= build
CFLAGS = -t cx16 -Oirs -I $(OUT)

all: $(OUT)/FARM.PRG

$(OUT)/scene.h: convert.py
	$(PYTHON) convert.py $(KFG) $(HNM) $(GAM) $(OUT) $(SOUNDS)

$(OUT)/FARM.PRG: main.c test.h fx.s sound.s $(OUT)/scene.h
	$(CL65) $(CFLAGS) $(FLAGS) -o $@ main.c fx.s sound.s
	rm -f main.o fx.o sound.o

clean:
	rm -rf $(OUT)

.PHONY: all clean
