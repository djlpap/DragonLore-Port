/* Included by main.c with -DTEST: draw each case of cases.h ({view, ticks walked},
 * ticks not falling) in turn, print what each cost in cycles to the emulator's
 * console, and stop with a dump of the last. */
#include "cases.h"

static void Out(const char *s)
{
    while(*s) {
        uint8_t c = *s++;
        POKE(0x9FBB, c >= 0xC1 && c <= 0xDA ? c - 0x80 : c);
    }
}

static void Test(void)
{
    static char line[80];
    uint8_t n, i;
    uint16_t ticks = 0;
    uint32_t start, go, load;

    for(n = 0; n < sizeof cases / sizeof *cases; n++) {
        while(ticks < cases[n].ticks) {
            Idle();
            ++ticks;
        }
        start = Cycles();
        if(SlotOf(cases[n].view) == 0xFF) {
            StopLoad();
            StartLoad(cases[n].view);
            while(loading)
                LoadMore();
        }
        load = Cycles() - start;
        start = Cycles();
        GoTo(cases[n].view);
        go = Cycles() - start;
        for(i = 0; i < 5; i++)
            spent[i] = 0;
        start = mark = Cycles();
        Draw();
        PHASE(3)
        start = Cycles() - start;
        waitvsync();
        mark = Cycles();
        Swap();
        PHASE(4)
        sprintf(line, "CASE %u %u ALL %lu PLACE %lu COPY %lu ", cases[n].view, ticks, start + spent[4], spent[0], spent[1]);
        Out(line);
        sprintf(line, "SCALE %lu HIDE %lu SHOW %lu GO %lu LOAD %lu;", spent[2], spent[3], spent[4], go, load);
        Out(line);
    }
    waitvsync();
    waitvsync();
    POKE(0x9FB4, 1);
    __asm__("jmp $FFFF");
}
