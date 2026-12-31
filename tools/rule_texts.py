"""The rules of a battle or a mission as a text, from the disc's mission script: a part of level_texts.py, which writes levels/rules_NN.txt with
it (levels/README.md says what the files hold). The level editor's docs/FORMATS.md, "Mission script", describes the script.
"""
import struct

FIRST_ENTRY, SCRIPTS = 559, 54
NONE = -1
NO_TEXT = 255
RULE, UNITS_BACK, SENSOR, CONDITION, WON, LOST, BURNT, TEAM, TURNED, ANIMATION, SCENERY, STEAM, BONUS, MOST_POINTS, FEWEST_POINTS = range(1, 16)
ENDINGS = {WON: "won", LOST: "lost", BONUS: "bonus", MOST_POINTS: "most points", FEWEST_POINTS: "fewest points"}
WHAT_A_RULE_DOES = {NONE: "", 0: " start crates", 1: " stop crates", 2: " send units", 3: " take units", 4: " switch on", 5: " switch off",
                    6: " paint", 7: " send vehicles"}
MEASURES = ("alive", "inside", "health", "temperature", "taken", "clock", "goal", "items", "riding")
ALIVE, _, HEALTH, TEMPERATURE = range(4)
WHO = ("", " of teams", " of animals", " of players")
AS_IT_IS = 360                                   # the angle of a team's camera that says so, below 0 too

TESTS = {0: "{a} is {value}", 1: "{a} below {value}", 2: "{a} above {value}", 7: "{a} is sensor {b}", 8: "{a} is switch {b}",
         9: "{a} below sensor {b}", 10: "{a} below switch {b}", 11: "{a} above sensor {b}", 12: "{a} above switch {b}",
         13: "{a} just {taken}", 14: "{a} belongs to {value}"}
ACTIONS = {3: "take {value} from {a}", 4: "add {value} to {a}", 5: "lower {a} by {value}", 6: "raise {a} by {value}", 15: "start {a}",
           16: "stop {a}", 17: "start {a}", 18: "stop {a}", 19: "mark {value}", 20: "message {value}"}
RAISE_AND_LOWER = (5, 6)                         # by 0 counts as by 1


class Script:
    """The records of a script by their sort, each a list of its numbers"""

    def __init__(self, data):
        self.data, self.at = data, 0x38
        records, start = struct.unpack_from("<2h", data, 0x28)
        self.time, self.shown, self.shown_of, self.powerups = struct.unpack_from("<i2hi", data, 0x2C)
        self.start = self.words(start)
        self.of = {sort: [] for sort in range(1, 16)}
        self.endings = []
        for _ in range(records):
            sort = self.words(1)[0]
            record = getattr(self, "read_%d" % (WON if sort in ENDINGS else sort), None)
            record = record() if record else self.words({UNITS_BACK: 3, CONDITION: 4, TURNED: 3, ANIMATION: 8, SCENERY: 4}[sort])
            if sort in ENDINGS:
                self.endings.append((sort, record))
            self.of[sort].append(record)
        if self.at != len(data):
            raise ValueError("the script goes on after its last record")

    def take(self, layout):
        values = struct.unpack_from("<" + layout, self.data, self.at)
        self.at += struct.calcsize("<" + layout)
        return values

    def words(self, count):
        return list(self.take("%di" % count))

    def rows(self, count, width):
        return [self.words(width) for _ in range(count)]

    def read_1(self):
        mode, *counts, owner, others, vehicles = self.take("i12B2hi")
        zones, _, placed, units, conditions, objects, wrecks, crates, animations, ready, strengths, unknown = counts
        if unknown:
            raise ValueError("a rule with a list of unknown meaning")
        return {"mode": mode, "points": (owner, others), "zone": self.rows(zones, 2), "units": self.rows(units, 2), "placed": self.rows(placed, 4),
                "conditions": self.words(conditions), "object": self.rows(objects, 2), "vehicle": self.rows(wrecks, 2),
                "crate": self.rows(crates, 4), "animation": self.rows(animations, 1), "ready": self.rows(ready, 1),
                "strength": self.rows(strengths, 2), "vehicles": self.rows(vehicles, 4)}

    def read_3(self):
        _, mode, who, types, teams, zones, on, strength, vehicles, owner, items = self.words(11)
        return {"mode": mode, "who": who, "on": on, "strength": strength, "owner": owner, "types": self.rows(types, 2),
                "teams": self.rows(max(teams, 0), 2), "vehicles": self.rows(vehicles, 2), "items": self.words(items), "zones": self.rows(zones, 4)}

    def read_5(self):
        conditions, teams, opens, lost, prize, _, won, _, missions = self.take("3b5Bi")
        return {"conditions": self.words(conditions), "teams": self.words(max(teams, 0)), "opens": self.words(opens),
                "missions": self.words(missions), "text when lost": lost, "text when won": won, "text of the prize": prize}

    def read_7(self):
        return self.rows(self.words(1)[0], 4)

    def read_8(self):
        enemies, allies, team, angle, item, recipe = self.words(6)
        return team, angle, item, recipe, self.words(enemies), self.words(allies)

    def read_12(self):
        _, pairs = self.take("2h")
        more = self.words(1)[0]
        return self.words(2 * pairs + more)


def spaced(values):
    return " ".join(str(value) for value in values)


def sensor_line(number, sensor):
    lists = [("types", [kind for kind, _ in sensor["types"]])]
    lists += [("teams", ["%d%s" % (team, "a" if animals else "") for team, animals in sensor["teams"]])]
    lists += [("vehicles", [kind for kind, _ in sensor["vehicles"]]), ("items", sensor["items"])]
    lists += [("zone", zone) for zone in sensor["zones"]]
    counter = sensor["mode"] == ALIVE and not any(values for _, values in lists)
    line = "%d %s%s" % (number, "counter" if counter else MEASURES[sensor["mode"]], WHO[sensor["who"]])
    if sensor["mode"] in (HEALTH, TEMPERATURE):
        line += " by %d" % sensor["strength"]
    if sensor["owner"] != NONE:
        line += " owner %d" % sensor["owner"]
    if sensor["on"] != NONE:
        line += " switch %d" % sensor["on"]
    return line + "".join(" %s %s" % (name, spaced(values)) for name, values in lists if values)


class Blocks:
    """Lines of which some begin a block and the others, two places in, are its parts"""

    def __init__(self):
        self.lines = []

    def begin(self, line):
        self.lines += [""] * bool(self.lines) + [line]

    def __iadd__(self, parts):
        self.lines += ["  " + line for line in parts]
        return self


def rules_text(data):
    script, lines = Script(data), ["TBRULES 1"]
    if script.time > 0:
        lines.append("time %d" % script.time)
    if script.shown != NONE:
        lines.append("shown %d of %d" % (script.shown, script.shown_of))
    if not script.powerups:
        lines.append("powerups off")

    def section(name, comment, rows):
        if rows:
            lines.extend(["", *("# " + line for line in comment.split("\n")), "[%s]" % name, *rows])

    def named(number):
        return "none" if number == NONE else str(number)

    def step(number):
        a, operation, value, b = script.of[CONDITION][number]
        value = value or 1 if operation in RAISE_AND_LOWER else value
        words = {"a": named(a), "b": named(b), "value": value, "taken": "taken" if value else "left"}
        return "when " + TESTS[operation].format(**words) if operation in TESTS else "do " + ACTIONS[operation].format(**words)

    section("start", "Done as the battle begins", [step(number)[len("do "):] for number in script.start])
    section("sensors", "What the rules look at, numbered from 0. A zone: x, z, wide, deep, two places to a square, z from the near side",
            [sensor_line(number, one) for number, one in enumerate(script.of[SENSOR])])
    rows = Blocks()
    for number, rule in enumerate(script.of[RULE]):
        rows.begin("rule %d%s" % (number, WHAT_A_RULE_DOES[rule["mode"]]))
        rows += [step(condition) for condition in rule["conditions"]]
        rows += ["object " + spaced(place) for place in rule["object"]] + ["vehicle " + spaced(place) for place in rule["vehicle"]]
        rows += ["crate zone " + spaced(place) for place in rule["zone"]]
        rows += ["units %d of %d" % (count, kind) for kind, count in rule["units"]]
        rows += ["units %d of %d at %d %d" % (count, kind, x, z) for kind, count, x, z in rule["placed"]]
        rows += ["black crate %d at %d %d" % (toy, x, z) for x, z, _, toy in rule["crate"]]
        rows += ["animation %d" % one for one, in rule["animation"]] + ["ready %d" % one for one, in rule["ready"]]
        rows += ["strength of %d is %d" % (one, value) for one, value in rule["strength"]]
        rows += ["vehicles %d of %d at %d %d" % (count, kind, x, z) for kind, count, x, z in rule["vehicles"]]
        if any(rule["points"]):
            rows += ["points %d others %d" % rule["points"]]
    section("rules", "A rule is done once, when all that is said after \"when\" holds and its objects are destroyed", rows.lines)
    rows = Blocks()
    for sort, ending in script.endings:
        rows.begin(ENDINGS[sort])
        rows += [step(condition) for condition in ending["conditions"]]
        rows += ["%s %s" % (name, spaced(ending[name])) for name in ("teams", "opens", "missions") if ending[name]]
        rows += ["%s %d" % (name, ending[name]) for name in ("text when lost", "text when won", "text of the prize") if ending[name] != NO_TEXT]
    section("endings", "How it ends: the teams that win or lose, all when none is named. Texts are numbers: their words stay on the disc", rows.lines)
    rows = []
    for team, angle, item, recipe, enemies, allies in script.of[TEAM]:
        row = "%d" % team
        for name, value, nothing in (("looks", angle, (AS_IT_IS, -AS_IT_IS)), ("builds", item, (0,)), ("pile", recipe, (0,))):
            if value not in nothing:
                row += " %s %d" % (name, value)
        rows.append(row + "".join(" %s %s" % (name, spaced(teams)) for name, teams in (("enemies", enemies), ("allies", allies)) if teams))
    section("teams", "Of a team, or from 4 on of a team's animals: whose enemies and allies they are from the beginning", rows)
    section("units back", "In Capture, how long after it died a unit is back: its type, steps of 25 a second",
            [spaced(one[:2]) for one in script.of[UNITS_BACK]])
    section("animations", "Ground that a rule changes, numbered from 0: x, z, wide, deep in squares, then the first and last picture before and after",
            [spaced(one) for one in script.of[ANIMATION]])
    section("scenery", "What stands at a place is of a team's colour (9 nobody's) or has another life, -1 as it is: colour, life, x, z",
            [spaced(one) for one in script.of[SCENERY]])
    section("steam", "Where steam comes out, along a line: x, z of one end and of the other, where it drifts to (4096 all round), a number\n"
            "of unknown meaning", [spaced(one) for one in script.of[STEAM]])
    section("vehicles", "The vehicle nearest to a place looks another way: where to (4096 all round), x, z", [spaced(one) for one in script.of[TURNED]])
    section("burnt", "Ground that is burnt from the beginning: x, z, how far, how dark (64 the most)",
            [spaced((x, z, reach & 0xFF, dark)) for places in script.of[BURNT] for x, z, reach, dark in places])
    return "\n".join(lines) + "\n"
