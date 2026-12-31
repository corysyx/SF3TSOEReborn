#!/usr/bin/env python3
"""Plays the game's options screen without the game: runs the steps of flash/options.gfx as Flash would, with stand-ins for the rows' clips and
for the game, and presses buttons. For looking at what a change to that screen does (src/video/filter_row.cpp); no game data is in here.

  python scripts/testing/options_screen_check.py <the game's options.gfx> <the changed one>

The changed one comes from the test:  crt_filter_test <screens.zip> <file to write>
Says what the screen showed and told the game, in the main menu and in a fight's pause menu, and ends with "ok" when the changed screen has
the new row under CRT FILTER, goes through the rows as they're shown, and tells the game the same as before for all other rows.
"""
import struct
import sys

UNDEFINED = type("Undefined", (), {"__repr__": lambda s: "undefined", "__bool__": lambda s: False})()


class Thing:
    """An object of the screen's: members by name. Asking for one that isn't there gives undefined, as in Flash."""

    def __init__(self, **members):
        self.members = dict(members)

    def get(self, name):
        return self.members.get(name, UNDEFINED)

    def put(self, name, value):
        self.members[name] = value


class List(Thing):
    def __init__(self, items=()):
        super().__init__()
        self.items = list(items)

    def get(self, name):
        if name == "length":
            return len(self.items)
        if name == "push":
            return lambda *values: self.items.extend(values)
        if isinstance(name, (int, float)) and 0 <= int(name) < len(self.items):
            return self.items[int(name)]
        return UNDEFINED

    def put(self, name, value):
        index = int(name)
        while len(self.items) <= index:
            self.items.append(UNDEFINED)
        self.items[index] = value


class Anything(Thing):
    """A clip that the checks don't care about: has every member and can do everything."""

    def get(self, name):
        if name not in self.members:
            self.members[name] = Anything()
        return self.members[name]

    def __call__(self, *values):
        return UNDEFINED


class Timeline(Thing):
    """The screen itself: its clips are the names with "mc" in front; any other name is a variable of its steps."""

    def get(self, name):
        if name not in self.members and isinstance(name, str) and name.startswith("mc"):
            self.members[name] = Anything()
        return self.members.get(name, UNDEFINED)


class Row(Thing):
    """A row's clip, as the screen's own classes ListButton and ToggleButton behave (decoded from the file; a value wraps around)."""

    def __init__(self, kind, log):
        super().__init__(disabled=False, active=False, kind=kind, myLoc=0)
        self.log = log
        for name in ("init", "initData", "setToggleInfo", "setDifficulty", "toggleNum", "getLoc", "activate", "deactivate", "toggleDisable"):
            self.members[name] = getattr(self, "_" + name)

    def _init(self, text):
        self.put("name", text)

    def _initData(self, values):
        self.put("choicesArr", values)
        self._setToggleInfo(0)

    def _setToggleInfo(self, number):
        values = self.get("choicesArr")
        count = values.get("length") if isinstance(values, List) else 0
        if isinstance(number, (int, float)):
            number = count - 1 if number < 0 else 0 if number > count - 1 else number
        self.put("myLoc", number)

    _setDifficulty = _setToggleInfo

    def _toggleNum(self, by):
        self._setToggleInfo(self.get("myLoc") + by)

    def _getLoc(self):
        return self.get("myLoc")

    def _activate(self):
        self.put("active", True)

    def _deactivate(self, *_):
        self.put("active", False)

    def _toggleDisable(self, on):
        self.put("disabled", on)

    def shown(self):
        values = self.get("choicesArr")
        number = self.get("myLoc")
        return values.get(number) if isinstance(values, List) else None


class Function:
    def __init__(self, name, parameters, start, end, registers=0, flags=0):
        self.name, self.parameters, self.start, self.end, self.registers, self.flags = name, parameters, start, end, registers, flags


def number_of(value):
    if isinstance(value, bool):
        return int(value)
    if isinstance(value, (int, float)):
        return value
    if isinstance(value, str):
        try:
            return float(value) if value.strip() else float("nan")
        except ValueError:
            return float("nan")
    return float("nan") if value is UNDEFINED else 0 if value is None else float("nan")


def same(a, b):
    if (a is UNDEFINED or a is None) and (b is UNDEFINED or b is None):
        return True
    if isinstance(a, str) and isinstance(b, str):
        return a == b
    if isinstance(a, (Thing, Function)) or isinstance(b, (Thing, Function)) or callable(a) or callable(b):
        return a is b
    if a is UNDEFINED or a is None or b is UNDEFINED or b is None:
        return False
    return number_of(a) == number_of(b)


def text_of(value):
    if isinstance(value, float) and value == int(value):
        return str(int(value))
    return "undefined" if value is UNDEFINED else str(value)


class Screen:
    def __init__(self, flash, shell, platform):
        self.data = flash
        self.told, self.sounds, self.events, self.listeners, self.callbacks, self.rows = [], [], [], {}, {}, []
        self.words = []
        self.nav = None
        self.timeline = Timeline()
        self.timeline.put("addEventListener", lambda kind, name: self.listeners.__setitem__(kind, name))
        self.timeline.put("removeEventListener", lambda kind, name: self.listeners.pop(kind, None))
        main = Anything()
        main.put("attachMovie", self.attach)
        self.timeline.put("mcMain", main)
        self.root = Anything(shellID=shell)
        self.root.put("dispatchEvent", lambda event: self.events.append(self.plain(event)))
        self.everywhere = Anything(platform=platform, screen="16:9", backSwap=False, ver="full")
        self.everywhere.put("sendGameMessage", lambda name, values=UNDEFINED: self.told.append((name, self.plain(values))))
        self.everywhere.put("playSound", lambda which: self.sounds.append(which))
        outside = Anything()
        outside.get("external").get("ExternalInterface").put("addCallback", lambda name, on, function: self.callbacks.__setitem__(name, function))
        self.known = {"_global": self.everywhere, "_root": self.root, "this": self.timeline, "flash": outside, "com": Anything()}

    def plain(self, value):
        if isinstance(value, List):
            return [self.plain(v) for v in value.items]
        if isinstance(value, Thing):
            return {k: self.plain(v) for k, v in sorted(value.members.items())}
        return value

    def attach(self, kind, name, depth):
        assert all(row.depth != depth for row in self.rows), "two clips at one depth"
        row = Row(kind, self)
        row.depth = depth
        self.rows.append(row)
        return row

    # The file: the part with this screen's steps, and running them
    def frame(self):
        d = self.data
        at = 8 + (5 + 4 * (d[8] >> 3) + 7) // 8 + 4
        while at + 6 <= len(d):
            head = struct.unpack_from("<H", d, at)[0]
            long = head & 63 == 63
            size = struct.unpack_from("<I", d, at + 2)[0] if long else head & 63
            body = at + (6 if long else 2)
            if head >> 6 == 12 and b"btnArr6" in d[body:body + size]:
                return body, body + size
            at = body + size
        raise SystemExit("no options screen in this file")

    def variable(self, name, local):
        if local is not None and name in local:
            return local[name]
        if name in self.timeline.members:
            return self.timeline.members[name]
        return self.known.get(name, UNDEFINED)

    def call(self, function, values, this=None):
        if isinstance(function, Function):
            return self.run(function.start, function.end, function, list(values))
        if callable(function):
            return function(*values)
        return UNDEFINED

    def run(self, start, end, function=None, values=()):
        d, stack = self.data, []
        registers = [UNDEFINED] * 256
        local = None
        if function:
            local = {}
            if function.registers:  # the newer kind: some values come in registers
                next_register = 1
                for bit, value in ((0, self.timeline), (2, UNDEFINED), (4, UNDEFINED), (6, self.root), (7, UNDEFINED), (8, self.everywhere)):
                    if function.flags >> bit & 1:
                        registers[next_register] = value
                        next_register += 1
            for i, (register, name) in enumerate(function.parameters):
                value = values[i] if i < len(values) else UNDEFINED
                if register:
                    registers[register] = value
                else:
                    local[name] = value
        pop = stack.pop
        at = start
        while at < end:
            step = d[at]
            at += 1
            size = 0
            if step & 0x80:
                size = struct.unpack_from("<H", d, at)[0]
                at += 2
            body, at = at, at + size
            if step == 0:
                break
            elif step == 0x88:
                self.words = [w.decode("latin1") for w in d[body + 2:body + size].split(b"\0")[:-1]]
            elif step == 0x96:
                p = body
                while p < body + size:
                    kind = d[p]
                    p += 1
                    if kind == 0:
                        e = d.index(b"\0", p)
                        stack.append(d[p:e].decode("latin1"))
                        p = e + 1
                    elif kind == 2:
                        stack.append(None)
                    elif kind == 3:
                        stack.append(UNDEFINED)
                    elif kind == 4:
                        stack.append(registers[d[p]])
                        p += 1
                    elif kind == 5:
                        stack.append(bool(d[p]))
                        p += 1
                    elif kind == 6:
                        stack.append(struct.unpack("<d", d[p + 4:p + 8] + d[p:p + 4])[0])
                        p += 8
                    elif kind == 7:
                        stack.append(struct.unpack_from("<i", d, p)[0])
                        p += 4
                    elif kind == 8:
                        stack.append(self.words[d[p]])
                        p += 1
                    elif kind == 9:
                        stack.append(self.words[struct.unpack_from("<H", d, p)[0]])
                        p += 2
                    else:
                        raise SystemExit(f"a push of kind {kind}")
            elif step == 0x17:
                pop()
            elif step == 0x1C:
                stack.append(self.variable(pop(), local))
            elif step in (0x1D, 0x3C):
                value, name = pop(), pop()
                if step == 0x3C and local is not None or local is not None and name in local:
                    local[name] = value
                else:
                    self.timeline.put(name, value)
            elif step == 0x41:
                name = pop()
                if local is not None:
                    local.setdefault(name, UNDEFINED)
            elif step == 0x4E:
                name, thing = pop(), pop()
                stack.append(thing.get(name) if isinstance(thing, Thing) else UNDEFINED)
            elif step == 0x4F:
                value, name, thing = pop(), pop(), pop()
                if isinstance(thing, Thing):
                    thing.put(name, value)
            elif step == 0x3D:
                name, count = pop(), int(pop())
                values = [pop() for _ in range(count)]
                if name == "setNavData" and (local is None or name not in local):
                    self.nav = values[0]
                stack.append(self.call(self.variable(name, local), values))
            elif step == 0x52:
                name, thing, count = pop(), pop(), int(pop())
                values = [pop() for _ in range(count)]
                method = thing.get(name) if isinstance(thing, Thing) else UNDEFINED
                stack.append(self.call(method, values))
            elif step == 0x40:
                name, count = pop(), int(pop())
                values = [pop() for _ in range(count)]
                stack.append(List(values) if name == "Array" else Thing())
            elif step == 0x42:
                stack.append(List([pop() for _ in range(int(pop()))]))
            elif step == 0x43:
                thing = Thing()
                for _ in range(int(pop())):
                    value, name = pop(), pop()
                    thing.put(name, value)
                stack.append(thing)
            elif step == 0x47:
                b, a = pop(), pop()
                stack.append(text_of(a) + text_of(b) if isinstance(a, str) or isinstance(b, str) else number_of(a) + number_of(b))
            elif step in (0x0B, 0x0C, 0x0D):
                b, a = number_of(pop()), number_of(pop())
                stack.append(a - b if step == 0x0B else a * b if step == 0x0C else a / b)
            elif step in (0x49, 0x66):
                stack.append(same(pop(), pop()))
            elif step in (0x48, 0x67):
                b, a = number_of(pop()), number_of(pop())
                stack.append(a < b if step == 0x48 else a > b)
            elif step == 0x12:
                stack.append(not pop())
            elif step == 0x50:
                stack.append(number_of(pop()) + 1)
            elif step == 0x51:
                stack.append(number_of(pop()) - 1)
            elif step == 0x87:
                registers[d[body]] = stack[-1]
            elif step == 0x4C:
                stack.append(stack[-1])
            elif step == 0x26:
                pop()
            elif step == 0x3E:
                return pop()
            elif step == 0x99:
                at += struct.unpack_from("<h", d, body)[0]
            elif step == 0x9D:
                if pop():
                    at += struct.unpack_from("<h", d, body)[0]
            elif step in (0x9B, 0x8E):
                e = d.index(b"\0", body)
                name, p = d[body:e].decode("latin1"), e + 1
                count = struct.unpack_from("<H", d, p)[0]
                p += 2
                registers_used = flags = 0
                if step == 0x8E:
                    registers_used, flags = d[p], struct.unpack_from("<H", d, p + 1)[0]
                    p += 3
                parameters = []
                for _ in range(count):
                    register = 0
                    if step == 0x8E:
                        register = d[p]
                        p += 1
                    e = d.index(b"\0", p)
                    parameters.append((register, d[p:e].decode("latin1")))
                    p = e + 1
                length = struct.unpack_from("<H", d, p)[0]
                made = Function(name, parameters, at, at + length, registers_used or (1 if step == 0x8E else 0), flags)
                at += length
                if name:
                    self.timeline.put(name, made)
                else:
                    stack.append(made)
            else:
                raise SystemExit(f"step {step:#x} at {at:#x} isn't known here")
        return UNDEFINED

    # What a player does
    def press(self, button):
        name = self.listeners["ButtonPress"]
        self.call(self.timeline.get(name), [Thing(button=button)])

    def picked(self):
        return int(self.timeline.get("btnLoc"))

    def list(self):
        return self.timeline.get("objArr").items


VALUES = dict(volume=3, difficulty=4, defaultMode=1, filterMode=1, scanLines=1, ggpo=2, rounds=1, roundTime=2, HDTV=True)
LONGER = dict(filterMode=7, scanLines=5, curvedScreen=3)  # what only the changed screen can show


def play(flash, shell, platform, fewer_rows, values):
    """Opens the screen and presses everything. Gives what could be seen and what the game was told, row by row."""
    screen = Screen(flash, shell, platform)
    start, end = screen.frame()
    if fewer_rows:  # as menu/tidy_screens.cpp leaves the main menu: the list without CHANGE STORAGE DEVICE
        own = screen.call
        def call(function, values, this=None):
            if isinstance(function, Function) and function.name == "init":
                screen.timeline.put("objNames0", screen.timeline.get("objNames2"))
            return own(function, values)
        screen.call = call
    screen.run(start, end)
    assert screen.told == [("GetOptionsData", UNDEFINED)], screen.told
    screen.call(screen.callbacks["PopulateOptionsData"], [Thing(**values)])
    rows = screen.list()
    by_place = sorted(range(len(rows)), key=lambda i: rows[i].get("_y"))
    report = {"names": [rows[i].get("name") for i in by_place], "x": sorted({rows[i].get("_x") for i in by_place}),
              "y": [rows[i].get("_y") for i in by_place], "values": {rows[i].get("name"): rows[i].shown() for i in by_place},
              "numbers": {rows[i].get("name"): i for i in by_place}}
    # Down through all of them and once more, then up
    down, up = [], []
    for _ in range(len(rows) + 1):
        down.append(rows[screen.picked()].get("name"))
        assert [r.get("active") for r in rows].count(True) == 1 and rows[screen.picked()].get("active")
        screen.press("down")
    for _ in range(len(rows) + 1):
        screen.press("up")
        up.append(rows[screen.picked()].get("name"))
    report["down"], report["up"] = down, up
    # On each row: right, left, left, and A
    report["rows"] = {}
    for _ in range(len(rows)):
        row = rows[screen.picked()]
        screen.told.clear(), screen.events.clear()
        before = dict(screen.listeners)
        shown = [row.shown()]
        for way in ("right", "left", "left"):
            screen.press(way)
            shown.append(row.shown())
        screen.press("A")
        if screen.listeners != before:  # ADJUST SCREEN took the buttons: leave it
            screen.press("B")
            assert screen.listeners == before
        report["rows"][row.get("name")] = {"shown": shown, "told": list(screen.told), "events": list(screen.events), "select": screen.nav}
        screen.press("down")
    screen.told.clear(), screen.events.clear()
    screen.press("B")
    report["leaving"] = {"told": list(screen.told), "events": list(screen.events)}
    return report


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    before, after = (open(name, "rb").read() for name in sys.argv[1:3])
    ok = True

    def check(what, right):
        nonlocal ok
        ok = ok and right
        print(("  right: " if right else "  WRONG: ") + what)

    for shell, platform, fewer in (("frontend", "xbox", False), ("frontend", "xbox", True), ("frontend", "ps3", False), ("ingame", "xbox", False)):
        was, now = play(before, shell, platform, fewer, VALUES), play(after, shell, platform, fewer, VALUES | LONGER)
        print(f"{shell}, {platform}{', without the storage row' if fewer else ''}")
        print("  rows:", ", ".join(f"{name} = {now['values'][name]}" for name in now["names"]))
        ours = [name for name in now["names"] if name not in was["names"] and not name.endswith("FILTER") and not name.startswith("DRAW")]
        check("one new row", len(ours) == 1 and len(now["names"]) == len(was["names"]) + 1)
        new = ours[0] if ours else None
        place = now["names"].index(new) if new else -1
        check("it's under CRT FILTER, and the others keep their order", place > 0 and now["names"][place - 1] == "CRT FILTER"
              and len(now["names"][:place] + now["names"][place + 1:]) == len(was["names"]))
        check("the rows are as far apart as before, from the same height, and at the same place from the left",
              now["y"] == [was["y"][0] + i * (was["y"][1] - was["y"][0]) for i in range(len(now["y"]))] and now["x"] == was["x"])
        check("down and up go through the rows as they're shown, and around",
              now["down"] == (now["names"] + now["names"])[:len(now["down"])] and now["up"] == (now["names"][:1] + now["names"][::-1])[:len(now["up"])])
        check("its value is the one the game said, and changes to the next, back and to the one before",
              bool(new) and now["rows"][new]["shown"][0] is not None and now["values"][new] == now["rows"][new]["shown"][0]
              and len(set(now["rows"][new]["shown"][:3])) == 2 and now["rows"][new]["shown"][0] == now["rows"][new]["shown"][2])
        print("  the game is told:", now["rows"][new]["told"] if new else None)
        check("it tells the game one word for each change, and nothing else; A does nothing",
              bool(new) and len(now["rows"][new]["told"]) == 3 and all(values is UNDEFINED for _, values in now["rows"][new]["told"])
              and not now["rows"][new]["events"] and now["rows"][new]["select"] == 0)
        renamed = dict(zip(was["names"], now["names"][:place] + now["names"][place + 1:]))
        # The two filter rows have more values now, so there only the words count, and that the number is the one shown
        def told(report, name, longer):
            return [(word, None if longer else values) for word, values in report["rows"][name]["told"]]
        same_rows = all(told(was, a, a != b) == told(now, b, a != b) and was["rows"][a]["events"] == now["rows"][b]["events"]
                        and was["rows"][a]["select"] == now["rows"][b]["select"] and was["numbers"][a] == now["numbers"][b] for a, b in renamed.items())
        check("every other row has its number, tells the game the same, opens the same and shows SELECT the same", same_rows)
        filters = [(a, b) for a, b in renamed.items() if a != b]
        check("the two filter rows show the long lists' values, and tell the game their numbers",
              len(filters) == 2 and [now["values"][b] is not None and now["rows"][b]["told"][2][1]["val"] for _, b in filters] == [LONGER["filterMode"] - 1, LONGER["scanLines"] - 1])
        def left(report, longer):
            (save, values), rest = report["leaving"]["told"][0], report["leaving"]["told"][1:]
            return save, {k: v for k, v in values.items() if k not in longer}, {k: values[k] for k in longer if k in values}, rest, report["leaving"]["events"]
        check("leaving tells the game the same values, and goes to the same place", left(was, LONGER)[:2] == left(now, LONGER)[:2] and left(was, LONGER)[3:] == left(now, LONGER)[3:]
              and left(now, ("filterMode", "scanLines"))[2] == {"filterMode": LONGER["filterMode"] - 1, "scanLines": LONGER["scanLines"] - 1})
    print("ok" if ok else "NOT ok")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
