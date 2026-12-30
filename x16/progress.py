"""What convert.py says while it works: numbered steps, each with a bar, and at the end what there is to know."""
import multiprocessing
import os
import shutil
import signal
import sys
import time

DETAILS = 'LORE_DETAILS'     # (in the environment, as the helpers are processes of their own)


def detail(text):
    """What only matters to who works on this: with --details."""
    if os.environ.get(DETAILS):
        print(f'      ({text})', flush=True)


def clock(seconds):
    return f'{int(seconds) // 60}:{int(seconds) % 60:02}'


class Progress:
    def __init__(self, steps):
        self.steps, self.n, self.title, self.notes = steps, 0, None, []
        self.began = self.since = time.monotonic()
        self.drawn = 0
        self.live = sys.stdout.isatty() and not os.environ.get(DETAILS)      # else a line as each begins, and one as it ends

    def line(self, text, end=''):
        width = shutil.get_terminal_size().columns - 1
        print('\r' + text[:width].ljust(width) if self.live else text, end=end if self.live else '\n', flush=True)

    def step(self, title):
        self.n, self.title, self.since, self.drawn = self.n + 1, title, time.monotonic(), 0
        self.line(f'[{self.n}/{self.steps}] {title}...')

    def show(self, k, total, about='', left=False, counted=True):
        """k of total are made; `left`: they all take about as long, so say how long the rest will.
        Without `counted` only the bar is of any use."""
        now = time.monotonic()
        if not self.live or now - self.drawn < .1 and k < total:
            return
        self.drawn = now
        full = 20 * k // max(total, 1)
        text = f'[{self.n}/{self.steps}] {self.title:<18} [{"#" * full}{"-" * (20 - full)}] {100 * k // max(total, 1):3}%'
        if counted:
            text += f'  {k} of {total}'
        spent = now - self.since
        if left and spent > 15 and k < total:
            rest = spent * (total - k) / k
            text += f', about {rest / 60:.0f} min left' if rest > 90 else ', about a minute left'
        self.line(text + (f'  {about}' if about else ''))

    def done(self, what):
        self.line(f'[{self.n}/{self.steps}] {self.title:<18} {what}  ({clock(time.monotonic() - self.since)})', '\n')
        self.title = None

    def note(self, text):
        """For the end, where it isn't overlooked."""
        self.notes.append(text)

    def broken(self):
        """Before anything else is printed in the middle of a step."""
        if self.live and self.title:
            print()

    def end(self, lines):
        print(f'\nFinished in {clock(time.monotonic() - self.began)}.', *lines, sep='\n')
        for text in self.notes:
            print(f'\nNote: {text}')


def ignore_stop():
    """For the helpers: Ctrl+C reaches them too, and convert.py is who ends them."""
    signal.signal(signal.SIGINT, signal.SIG_IGN)


def stop_on_ctrl_c(progress, out):
    me = os.getpid()

    def stop(*_):
        if os.getpid() == me:
            progress.broken()
            print(f'\nStopped. What is in {out} is not complete: start again when you like, from the beginning.', flush=True)
            for helper in multiprocessing.active_children():
                helper.terminate()
        os._exit(130)
    signal.signal(signal.SIGINT, stop)
