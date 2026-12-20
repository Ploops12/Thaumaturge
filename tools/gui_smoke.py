"""Run on a dedicated 16:9 (1080p to 4K) Xvfb display. Requires xdotool and scrot."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time

build = Path(os.environ.get("THAUMATURGE_BUILD", Path(__file__).resolve().parents[1] / "build")).resolve()
out = Path(tempfile.mkdtemp(prefix="thaumaturge-ui-"))
print(out, flush=True)


width, height = map(int, subprocess.check_output(["xdotool", "getdisplaygeometry"]).split())
assert width * 9 == height * 16 and width >= 1920
scale = width / 1920


def xdo(*args):
    # The test coordinates use the same Full HD canvas as the creator.
    args = list(args)
    for index, arg in enumerate(args):
        if arg == "mousemove":
            for pos in (index + 1, index + 2):
                args[pos] = round(args[pos] * scale)
        elif arg == "sleep":
            args[index + 1] = float(args[index + 1]) * scale
    return subprocess.check_output(["xdotool", *map(str, args)]).decode().strip()


def click(x, y):
    xdo("mousemove", x, y, "sleep", ".06", "mousedown", 1, "sleep", ".13", "mouseup", 1, "sleep", ".16")


def drag(x, y, target_x, target_y):
    xdo("mousemove", x, y, "sleep", ".10", "mousedown", 1, "sleep", ".18",
        "mousemove", target_x, target_y, "sleep", ".25", "mouseup", 1, "sleep", ".30")


def nav(index):
    click(197 + 305 * index, 75)


def shot(name):
    xdo("mousemove", 4, 4)
    time.sleep(.28)
    subprocess.run(["scrot", "-q", "10", out / (name + ".png")], check=True)


def launch():
    process = subprocess.Popen([build / "thaumaturge_gui"], cwd=out)
    wid = xdo("search", "--sync", "--onlyvisible", "--pid", process.pid, "--name", "Thaumaturge").splitlines()[0]
    time.sleep(.5)
    xdo("windowmove", wid, 0, 0, "windowraise", wid, "windowfocus", wid)
    time.sleep(.65)
    return process, wid


def choose(y, index=0):
    click(570, y)
    select_row(index)


def select_row(index=0):
    for _ in range(index + 2):  # Skip the close control.
        xdo("keydown", "Tab", "sleep", ".075", "keyup", "Tab", "sleep", ".065")
    xdo("keydown", "Return", "sleep", ".075", "keyup", "Return", "sleep", ".16")


def setup(job, race):
    if race == "orc":
        click(142, 711)
        click(1440, 292)
        shot("orc")
        click(960, 468)
        shot("guardian")
        select_row(2)
    elif race == "drakari":
        click(152, 461)
        click(1440, 292)
        shot("drakari")
        click(550, 517)  # Fire
        click(1710, 432)
        select_row()
        shot("inheritance")
    else:
        click(153, 164)
        click(1440, 292)
        for y in (432, 478, 525):
            click(1710, y)
            select_row()
    shot("attributes-" + race + job)
    nav(1)
    idx = {"warrior": 0, "magus": 2, "ranger": 4, "scion": 8}[job]
    click(150, 182 + 94 * idx)
    shot("class-" + race + job)
    for y in {"warrior": [], "magus": [300], "ranger": [300, 375, 454, 667], "scion": [300]}[job]:
        choose(y)
    # The ability tree scrolls independently of the class gifts and choices.
    first, second, last, leaf = {
        "warrior": (352, 651, 810, 735), "magus": (410, 798, 835, 758),
        "ranger": (440, 861, 812, 720), "scion": (397, 739, 795, 703),
    }[job]
    click(936, first)
    click(936, second)
    xdo("mousemove", 1300, 655, "sleep", ".1", "keydown", "End", "sleep", ".25", "keyup", "End")
    time.sleep(.28)
    click(936, last)
    click(1180, leaf)
    shot("tree-" + race + job)
    nav(2)
    for y in (294, 373, 452):
        click(220, y)
    shot("skills-" + race + job)
    nav(3)
    shot("arts-" + race + job)


def heat(wid=None):
    click(160, 212)  # Fire
    click(156, 235)  # Contact
    click(160, 211)  # Search all effects
    xdo("type", "--delay", 75, "heat")
    time.sleep(.28)
    drag(150, 273, 650, 440)
    shot("heat" if wid else "cantrip")
    if wid:
        xdo("windowfocus", wid, "sleep", ".12", "keydown", "F11", "sleep", ".20", "keyup", "F11")
        time.sleep(.4)
        for size_x, size_y in [(1280, 720), (1600, 900)]:
            xdo("windowsize", wid, size_x, size_y, "windowmove", wid, 0, 0)
            time.sleep(.4)
            shot(f"editor-{size_x}")
        xdo("windowfocus", wid, "sleep", ".12", "keydown", "F11", "sleep", ".20", "keyup", "F11")
        time.sleep(.6)
        shot(f"editor-{width}")
        geometry = xdo("getwindowgeometry", "--shell", wid)
        assert f"WIDTH={width}" in geometry and f"HEIGHT={height}" in geometry, geometry
    click(1650, 1044)


def staged_psalm():
    click(222, 158)  # Psalms
    click(1730, 232)
    click(160, 212)  # Fire
    click(150, 303)  # Projectile
    click(710, 112)
    click(150, 372)  # Area
    click(1150, 111)
    click(166, 211)
    xdo("type", "--delay", 60, "heat")
    click(119, 270)
    shot("bindings")
    select_row()  # Heat on impact
    click(179, 169)  # Clear search
    click(166, 211)
    xdo("type", "--delay", 60, "burning")
    click(119, 270)  # Burning field can only bind to Area
    click(1610, 110)
    click(96, 249)  # Crimson
    click(810, 1044)
    xdo("type", "--delay", 55, "Emberfall")
    shot("themed")
    click(1650, 1044)


def exercise(job, race):
    proc, wid = launch()
    name = race + job
    try:
        setup(job, race)
        if job == "magus":
            click(250, 409)
            heat()
        if job in ("magus", "scion"):
            click(680, 409)
        if name == "humanwarrior":
            click(1730, 232)  # New design
            heat(wid)
            click(1550, 157)  # Alchemy
            click(126, 275)  # Incendiary
            click(395, 429)  # Grenade
            click(118, 556)  # Damage
            click(160, 675)  # Heat
            shot("alchemy")
            click(1650, 975)
            click(126, 275)  # Incendiary
            click(395, 429)  # Grenade
            click(573, 550)  # Formation
            click(850, 663)  # Ice barrier
            shot("formation")
            click(1650, 975)
            click(900, 165)
            click(176, 260)  # Endless
            click(410, 440)  # Saved psalm
            shot("artifice")
            click(165, 518)
            click(165, 714)
            shot("enchanted")
            click(1650, 975)
            shot("saved")
            staged_psalm()
        nav(2)
        click(1640, 166)
        nav(4)
        shot("equipment-" + name)
        if name == "humanwarrior":
            drag(1050, 403, 274, 349)
            shot("shop")
            click(891, 392)  # Remove the stack
            click(1246, 421)  # Raise the market counter to two
            drag(1050, 403, 274, 349)
            shot("stack")
        nav(5)
        click(257, 170)
        xdo("type", "--delay", 55, name)
        time.sleep(.4)
        click(199, 391)  # Expand the first racial feature.
        shot("sheet-" + name)
        click(1770, 1050)
        click(1170, 598)
        time.sleep(.45)
        filename = out / (name + ".json")
        if not filename.exists():
            print("Export failed", name, flush=True)
            return False
        with filename.open() as stream:
            subprocess.run([build / "thaumaturge", "--validate"], stdin=stream, stdout=subprocess.DEVNULL, check=True)
        data = json.loads(filename.read_text())
        if name == "humanwarrior":
            assert [item["id"] for item in data["inventory"]] == ["maul"]
            assert data["inventory"][0]["quantity"] == 2
            book = data["designs"]
            assert book["alchemy"][0]["aspect"] == "incendiary"
            assert book["alchemy"][0]["dc"] == 15
            assert book["alchemy"][1]["result"] == "ice_barrier"
            assert not {"batch", "rush", "source_talents"}.intersection(book["alchemy"][1])
            assert book["artifices"][0]["dc"] == 29
            assert book["artifices"][0]["study_by_aspect"]["fire"] == "elemental"
            assert book["alchemy"][0]["use"]["seconds"] == 10
            assert book["artifices"][0]["psalm"] == book["psalms"][0]
            assert book["psalms"][0]["effects"][0]["id"] == "heat"
            staged = book["psalms"][1]
            assert staged["name"] == staged["custom_name"] == "Emberfall"
            assert book["psalms"][0]["name"] == "Touch of Flame"
            assert staged["delivery"] == "series"
            assert [(e["id"], e["delivery"], e["stage"]) for e in staged["effects"]] == [
                ("heat", "projectile", 1), ("burning_field", "area_of_effect", 2)]
            assert staged["uri_cost"] == 7 and staged["descriptors"]["appearance"] == "crimson"
        if job == "warrior":
            assert "warrior_background" not in data["class_features"]
        if job == "magus":
            assert data["thaumaturgy"]["cantrips"][0]["effects"][0]["id"] == "heat"
        if job == "scion":
            assert "thaumetic_battery" in data["class_features"]
        if race == "drakari":
            heart = data["racial_effects"]["heartfire"]
            assert heart["elemental_aspect"] == "fire" and not heart["requires_psalm"]
            assert "heartfire" not in data.get("designs", {})
            assert heart["free_effect_uri_equivalent_limit"] == 2
        if race == "orc":
            assert data["racial_choices"]["guardian_spirit"] == "crusher"
        print(name, "validated", list(data.get("designs", {})), flush=True)
        return data["identity"]["class"] == job and data["identity"]["race"] == race
    finally:
        proc.terminate()
        proc.wait()


if __name__ == "__main__":
    routes = [("warrior", "orc"), ("warrior", "drakari"), ("warrior", "human"), ("magus", "human"), ("ranger", "human"), ("scion", "human")]
    results = [exercise(job, race) for job, race in routes]
    assert all(results)
